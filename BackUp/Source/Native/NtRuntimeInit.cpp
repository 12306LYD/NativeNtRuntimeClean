#include"NtRuntimeInit.h"

#include"../Utily/Utily.h"
#include"../Utily/PeParser.h"

#include"../Native/NtImageLoader.h"
#include"../Utily/StubAnalyzer.h"

namespace NativeInit
{
    constexpr std::size_t ExecutablePageSize = 0x1000;

    //保存函数序号 和对应hash 的结构
    struct RoutineDescriptor
    {
        HashValue::RoutineId Id;
        HashValue::Routine Hash;
    };

    constexpr RoutineDescriptor RoutineDescriptors[] =
    {
        { HashValue::RoutineId::QueryVirtualMemory, HashValue::Routine::NtQueryVirtualMemory },
        { HashValue::RoutineId::AllocateVirtualMemory, HashValue::Routine::NtAllocateVirtualMemory },
        { HashValue::RoutineId::FreeVirtualMemory, HashValue::Routine::NtFreeVirtualMemory },
        { HashValue::RoutineId::ProtectVirtualMemory, HashValue::Routine::NtProtectVirtualMemory },
        { HashValue::RoutineId::ReadVirtualMemory, HashValue::Routine::NtReadVirtualMemory },
        { HashValue::RoutineId::WriteVirtualMemory, HashValue::Routine::NtWriteVirtualMemory },
        { HashValue::RoutineId::QueryInformationProcess, HashValue::Routine::NtQueryInformationProcess },
        { HashValue::RoutineId::QueryInformationThread, HashValue::Routine::NtQueryInformationThread },
        { HashValue::RoutineId::OpenProcess, HashValue::Routine::NtOpenProcess },
        { HashValue::RoutineId::CreateThreadEx, HashValue::Routine::NtCreateThreadEx },
        { HashValue::RoutineId::TerminateProcess, HashValue::Routine::NtTerminateProcess },
        { HashValue::RoutineId::SuspendThread, HashValue::Routine::NtSuspendThread },
        { HashValue::RoutineId::GetContextThread, HashValue::Routine::NtGetContextThread },
        { HashValue::RoutineId::SetContextThread, HashValue::Routine::NtSetContextThread },
        { HashValue::RoutineId::CreateUserProcess, HashValue::Routine::NtCreateUserProcess },
        { HashValue::RoutineId::QueryObject, HashValue::Routine::NtQueryObject },
        { HashValue::RoutineId::QueryKey, HashValue::Routine::NtQueryKey },
        { HashValue::RoutineId::DuplicateObject, HashValue::Routine::NtDuplicateObject },
        { HashValue::RoutineId::ZwCreateFile, HashValue::Routine::ZwCreateFile },
        {HashValue::RoutineId::ZwOpenFile, HashValue::Routine::ZwOpenFile },
        { HashValue::RoutineId::WriteFile, HashValue::Routine::NtWriteFile },
        { HashValue::RoutineId::ReadFile, HashValue::Routine::NtReadFile },
        { HashValue::RoutineId::QueryInformationFile, HashValue::Routine::NtQueryInformationFile },
        { HashValue::RoutineId::FsControlFile, HashValue::Routine::NtFsControlFile },
        { HashValue::RoutineId::SetInformationFile, HashValue::Routine::NtSetInformationFile },
        { HashValue::RoutineId::DeleteFileRoutine, HashValue::Routine::NtDeleteFile },
        { HashValue::RoutineId::CreateSection, HashValue::Routine::NtCreateSection },
        { HashValue::RoutineId::Close, HashValue::Routine::NtClose },
        { HashValue::RoutineId::DelayExecution, HashValue::Routine::NtDelayExecution },
        { HashValue::RoutineId::WaitForSingleObject, HashValue::Routine::NtWaitForSingleObject },
        { HashValue::RoutineId::OpenThread, HashValue::Routine::NtOpenThread },
        { HashValue::RoutineId::ResumeThread, HashValue::Routine::NtResumeThread },
    };

    static_assert(
        sizeof(RoutineDescriptors) / sizeof(RoutineDescriptors[0]) == static_cast<std::uint32_t>(HashValue::RoutineId::Count),
        "Routine descriptor table mismatch");

    struct RuntimeState
    {
        bool Initialized;
        void* NtdllBase;
        void* ExecutablePage;
        void* Routines[static_cast<std::uint32_t>(HashValue::RoutineId::Count)];
    };

    // 全局 runtime 状态。初始化后 Routines[index] 指向对应私有 syscall stub。
    RuntimeState Runtime = {};

    //从已经加载的nt 模块中获取指定函数地址
    void* GetNtdllRoutine(void* NtdllBase, HashValue::Routine RoutineHash)
    {
        return NtdllBase != nullptr
            ? Parser::GetExportRoutineAddressByHash(NtdllBase, RoutineHash)
            : nullptr;
    }

    //申请可执行内存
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

    //释放可执行内存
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

    //修改内存执行权限
    bool ProtectExecutablePageWithPrivateNt(void* Page)
    {
        const auto Index = static_cast<std::uint32_t>(HashValue::RoutineId::ProtectVirtualMemory);
        //这个时候可以使用自己拷贝的函数了 没必要再从nt 模块中获取函数地址了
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

        NtLoader::LoadedNtImage CustomNtModule;
        //展开自定义模块
        bool ret = NtLoader::LoadCleanNtdllImage(NtdllBase, &CustomNtModule);
        // 每个 routine 固定占用 PrivateStubSize，便于用 RoutineId 直接索引。
        bool Seen[static_cast<std::uint32_t>(HashValue::RoutineId::Count)] = {};
        auto* Cursor = static_cast<std::uint8_t*>(ExecutablePage);
        for (const RoutineDescriptor& Descriptor : RoutineDescriptors)
        {
            const auto Index = static_cast<std::uint32_t>(Descriptor.Id);
            if (Index >= static_cast<std::uint32_t>(HashValue::RoutineId::Count) || Seen[Index])
            {
                return false;
            }
            
            //从展开的模块中获取函数地址
            void* NtdllEntry = NtLoader::GetCleanExportRoutineAddressByHash(CustomNtModule, (uint32_t)Descriptor.Hash);
            if (NtdllEntry == nullptr)
            {
                return false;
            }
            //获取函数大小
           int Size =  Stub::GetFunctioonSize(NtdllEntry);
           //获取大小失败
           if (Size==0)
           {
               return false;
           }

           //大小超过申请的空间 这里不拷贝
           if (Size>64)
           {
               return false;
           }

           //拷贝数据
           Utily::CopyMemoryRaw(Cursor, NtdllEntry, Size);

           Runtime.Routines[Index] = Cursor;
           Seen[Index] = true;
           Cursor += 64;
           int a = 0;
        }

        //卸载展开的模块
        NtLoader::UnloadCleanNtdllImage(&CustomNtModule);


        return true;
    }
}



// runtime 初始化流程：
// 1. 通过 Utils 的 PEB/export 解析找到 ntdll 中的 Nt/Zw 导出入口。
// 2. 临时调用 ntdll 中的 NtAllocateVirtualMemory 分配一页可写可执行内存。
// 3. 从 ntdll 入口提取 syscall id，在私有页面中生成独立 syscall stub。
// 4. 使用私有 NtProtectVirtualMemory 把页面改成只读可执行。
bool NativeInit::InitializeRuntime()
{
    if (Runtime.Initialized)
    {
        return true;
    }

    void* NtdllBase = Parser::GetLoadedModuleBase(HashValue::Module::Ntdll);
    if (NtdllBase == nullptr)
    {
        return false;
    }
    void* Page = BootstrapAllocateExecutablePage(NtdllBase);
    if (Page == nullptr)
    {
        return false;
    }

    Utily::SetMemoryRaw(Page, 0xCC, ExecutablePageSize);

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

void NativeInit::ShutdownRuntime()
{
    if (Runtime.ExecutablePage != nullptr)
    {
        BootstrapFreeExecutablePage(Runtime.NtdllBase, Runtime.ExecutablePage);
    }

    Utily::SetMemoryRaw(&Runtime, 0, sizeof(Runtime));
}

bool NativeInit::IsRuntimeInitialized()
{
    return Runtime.Initialized;
}

void* NativeInit::GetRoutine(HashValue::RoutineId Id)
{
    const auto Index = static_cast<std::uint32_t>(Id);
    if (Index >= static_cast<std::uint32_t>(HashValue::RoutineId::Count))
    {
        return nullptr;
    }
    return Runtime.Routines[Index];
}


