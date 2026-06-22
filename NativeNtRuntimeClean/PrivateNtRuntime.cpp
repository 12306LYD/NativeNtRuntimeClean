#include "PrivateNtRuntime.h"

#include "Utils.h"
#include "NtStubBuilder.h"

#include <Windows.h>

// runtime 初始化流程：
// 1. 通过 Utils 的 PEB/export 解析找到 ntdll 中的 Nt/Zw 导出入口。
// 2. 临时调用 ntdll 中的 NtAllocateVirtualMemory 分配一页可写可执行内存。
// 3. 从 ntdll 入口提取 syscall id，在私有页面中生成独立 syscall stub。
// 4. 使用私有 NtProtectVirtualMemory 把页面改成只读可执行。
namespace NativeNt::Internal
{
    namespace
    {
        constexpr std::size_t ExecutablePageSize = 0x1000;

        constexpr std::uint32_t ToHash(HashValue::Routine Value)
        {
            return static_cast<std::uint32_t>(Value);
        }

        struct RoutineDescriptor
        {
            RoutineId Id;
            HashValue::Routine Hash;
        };

        constexpr RoutineDescriptor RoutineDescriptors[] =
        {
            { RoutineId::QueryVirtualMemory, HashValue::Routine::NtQueryVirtualMemory },
            { RoutineId::AllocateVirtualMemory, HashValue::Routine::NtAllocateVirtualMemory },
            { RoutineId::FreeVirtualMemory, HashValue::Routine::NtFreeVirtualMemory },
            { RoutineId::ProtectVirtualMemory, HashValue::Routine::NtProtectVirtualMemory },
            { RoutineId::ReadVirtualMemory, HashValue::Routine::NtReadVirtualMemory },
            { RoutineId::WriteVirtualMemory, HashValue::Routine::NtWriteVirtualMemory },
            { RoutineId::QueryInformationProcess, HashValue::Routine::NtQueryInformationProcess },
            { RoutineId::QueryInformationThread, HashValue::Routine::NtQueryInformationThread },
            { RoutineId::OpenProcess, HashValue::Routine::NtOpenProcess },
            { RoutineId::CreateThreadEx, HashValue::Routine::NtCreateThreadEx },
            { RoutineId::TerminateProcess, HashValue::Routine::NtTerminateProcess },
            { RoutineId::SuspendThread, HashValue::Routine::NtSuspendThread },
            { RoutineId::GetContextThread, HashValue::Routine::NtGetContextThread },
            { RoutineId::SetContextThread, HashValue::Routine::NtSetContextThread },
            { RoutineId::CreateUserProcess, HashValue::Routine::NtCreateUserProcess },
            { RoutineId::QueryObject, HashValue::Routine::NtQueryObject },
            { RoutineId::QueryKey, HashValue::Routine::NtQueryKey },
            { RoutineId::DuplicateObject, HashValue::Routine::NtDuplicateObject },
            { RoutineId::ZwCreateFile, HashValue::Routine::ZwCreateFile },
            { RoutineId::ZwOpenFile, HashValue::Routine::ZwOpenFile },
            { RoutineId::WriteFile, HashValue::Routine::NtWriteFile },
            { RoutineId::ReadFile, HashValue::Routine::NtReadFile },
            { RoutineId::QueryInformationFile, HashValue::Routine::NtQueryInformationFile },
            { RoutineId::FsControlFile, HashValue::Routine::NtFsControlFile },
            { RoutineId::SetInformationFile, HashValue::Routine::NtSetInformationFile },
            { RoutineId::DeleteFileRoutine, HashValue::Routine::NtDeleteFile },
            { RoutineId::CreateSection, HashValue::Routine::NtCreateSection },
            { RoutineId::Close, HashValue::Routine::NtClose },
            { RoutineId::DelayExecution, HashValue::Routine::NtDelayExecution },
            { RoutineId::WaitForSingleObject, HashValue::Routine::NtWaitForSingleObject },
            { RoutineId::OpenThread, HashValue::Routine::NtOpenThread },
            { RoutineId::ResumeThread, HashValue::Routine::NtResumeThread },
        };

        static_assert(
            sizeof(RoutineDescriptors) / sizeof(RoutineDescriptors[0]) == static_cast<std::uint32_t>(RoutineId::Count),
            "Routine descriptor table mismatch");

        struct RuntimeState
        {
            bool Initialized;
            void* NtdllBase;
            void* ExecutablePage;
            void* Routines[static_cast<std::uint32_t>(RoutineId::Count)];
        };

        // 全局 runtime 状态。初始化后 Routines[index] 指向对应私有 syscall stub。
        RuntimeState Runtime = {};

        void* GetNtdllRoutine(void* NtdllBase, HashValue::Routine RoutineHash)
        {
            return NtdllBase != nullptr
                ? GetExportRoutineAddressByHash(NtdllBase, RoutineHash)
                : nullptr;
        }

        void* BootstrapAllocateExecutablePage(void* NtdllBase)
        {
            // runtime 还没有完成初始化时，只能临时借用 ntdll 原始入口分配 stub 页面。
            const auto Function = reinterpret_cast<NativeNt::NtAllocateVirtualMemoryPtr>(
                GetNtdllRoutine(NtdllBase, HashValue::Routine::NtAllocateVirtualMemory));
            if (Function == nullptr)
            {
                return nullptr;
            }

            void* BaseAddress = nullptr;
            SIZE_T RegionSize = ExecutablePageSize;
            const NativeNt::NtStatus Status = Function(
                GetCurrentProcess(),
                &BaseAddress,
                0,
                &RegionSize,
                MEM_RESERVE | MEM_COMMIT,
                PAGE_EXECUTE_READWRITE);

            return NativeNt::IsSuccess(Status) ? BaseAddress : nullptr;
        }

        void BootstrapFreeExecutablePage(void* NtdllBase, void* Page)
        {
            if (Page == nullptr)
            {
                return;
            }

            // 初始化失败或退出时释放 stub 页面；这里同样属于 bootstrap 阶段。
            const auto Function = reinterpret_cast<NativeNt::NtFreeVirtualMemoryPtr>(
                GetNtdllRoutine(NtdllBase, HashValue::Routine::NtFreeVirtualMemory));
            if (Function == nullptr)
            {
                return;
            }

            void* BaseAddress = Page;
            SIZE_T RegionSize = 0;
            Function(GetCurrentProcess(), &BaseAddress, &RegionSize, MEM_RELEASE);
        }

        bool ProtectExecutablePageWithPrivateNt(void* Page)
        {
            const auto Index = static_cast<std::uint32_t>(RoutineId::ProtectVirtualMemory);
            const auto Function = reinterpret_cast<NativeNt::NtProtectVirtualMemoryPtr>(Runtime.Routines[Index]);
            if (Function == nullptr)
            {
                return false;
            }

            void* BaseAddress = Page;
            SIZE_T RegionSize = ExecutablePageSize;
            ULONG OldProtect = 0;
            const NativeNt::NtStatus Status = Function(
                GetCurrentProcess(),
                &BaseAddress,
                &RegionSize,
                PAGE_EXECUTE_READ,
                &OldProtect);

            return NativeNt::IsSuccess(Status);
        }

        bool BuildRoutineTable(void* NtdllBase, void* ExecutablePage)
        {
            // 每个 routine 固定占用 PrivateStubSize，便于用 RoutineId 直接索引。
            bool Seen[static_cast<std::uint32_t>(RoutineId::Count)] = {};
            auto* Cursor = static_cast<std::uint8_t*>(ExecutablePage);
            for (const RoutineDescriptor& Descriptor : RoutineDescriptors)
            {
                const auto Index = static_cast<std::uint32_t>(Descriptor.Id);
                if (Index >= static_cast<std::uint32_t>(RoutineId::Count) || Seen[Index])
                {
                    return false;
                }

                void* NtdllEntry = GetNtdllRoutine(NtdllBase, Descriptor.Hash);
                if (NtdllEntry == nullptr)
                {
                    return false;
                }

                StubBuildResult Result = BuildPrivateNtStub(Cursor, NtdllEntry);
                if (!Result.Succeeded || Result.BytesWritten == 0 || Result.BytesWritten > PrivateStubSize)
                {
                    return false;
                }

                Runtime.Routines[Index] = Cursor;
                Seen[Index] = true;
                Cursor += PrivateStubSize;
            }

            return true;
        }

        HashValue::Routine GetRoutineHashValue(RoutineId Id)
        {
            for (const RoutineDescriptor& Descriptor : RoutineDescriptors)
            {
                if (Descriptor.Id == Id)
                {
                    return Descriptor.Hash;
                }
            }

            return static_cast<HashValue::Routine>(0);
        }
    }

    bool InitializeRuntime()
    {
        if (Runtime.Initialized)
        {
            return true;
        }

        void* NtdllBase = GetLoadedModuleBase(HashValue::Module::Ntdll);
        if (NtdllBase == nullptr)
        {
            return false;
        }

        void* Page = BootstrapAllocateExecutablePage(NtdllBase);
        if (Page == nullptr)
        {
            return false;
        }

        SetMemoryRaw(Page, 0xCC, ExecutablePageSize);

        if (!BuildRoutineTable(NtdllBase, Page))
        {
            BootstrapFreeExecutablePage(NtdllBase, Page);
            return false;
        }

        if (!ProtectExecutablePageWithPrivateNt(Page))
        {
            BootstrapFreeExecutablePage(NtdllBase, Page);
            return false;
        }

        Runtime.NtdllBase = NtdllBase;
        Runtime.ExecutablePage = Page;
        Runtime.Initialized = true;
        return true;
    }

    void ShutdownRuntime()
    {
        if (Runtime.ExecutablePage != nullptr)
        {
            BootstrapFreeExecutablePage(Runtime.NtdllBase, Runtime.ExecutablePage);
        }

        SetMemoryRaw(&Runtime, 0, sizeof(Runtime));
    }

    bool IsRuntimeInitialized()
    {
        return Runtime.Initialized;
    }

    void* GetRoutine(RoutineId Id)
    {
        const auto Index = static_cast<std::uint32_t>(Id);
        if (Index >= static_cast<std::uint32_t>(RoutineId::Count))
        {
            return nullptr;
        }

        return Runtime.Routines[Index];
    }

    std::uint32_t GetRoutineHash(RoutineId Id)
    {
        const auto Index = static_cast<std::uint32_t>(Id);
        if (Index >= static_cast<std::uint32_t>(RoutineId::Count))
        {
            return 0;
        }

        return ToHash(GetRoutineHashValue(Id));
    }
}
