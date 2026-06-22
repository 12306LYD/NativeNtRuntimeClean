#include "Utils.h"

#include <Windows.h>
#include <intrin.h>

// Utils.cpp 尽量避免调用可替代的 Win32 API。
// 例如模块查找使用 PEB->Ldr，函数地址解析使用 PE export table。
namespace NativeNt::Internal
{
    std::uint32_t HashAnsiString(const char* Value);
    std::uint32_t HashWideStringIgnoreCase(const wchar_t* Value);
    std::uint32_t HashWideStringIgnoreCase(const wchar_t* Value, std::size_t CharacterCount);

    namespace
    {
        constexpr std::uint32_t ToHash(HashValue::Module Value)
        {
            return static_cast<std::uint32_t>(Value);
        }

        constexpr std::uint32_t ToHash(HashValue::Routine Value)
        {
            return static_cast<std::uint32_t>(Value);
        }

        std::size_t StringLength(const char* Value)
        {
            if (Value == nullptr)
            {
                return 0;
            }

            const char* Cursor = Value;
            while (*Cursor != '\0')
            {
                ++Cursor;
            }

            return static_cast<std::size_t>(Cursor - Value);
        }

        bool CopyWideText(wchar_t* Destination, std::uint32_t DestinationCount, const wchar_t* Source, std::size_t SourceLength)
        {
            if (Destination == nullptr || DestinationCount == 0 || Source == nullptr)
            {
                return false;
            }

            if (SourceLength + 1 > DestinationCount)
            {
                return false;
            }

            for (std::size_t Index = 0; Index < SourceLength; ++Index)
            {
                Destination[Index] = Source[Index];
            }

            Destination[SourceLength] = L'\0';
            return true;
        }

        void* GetCurrentPeb()
        {
#if defined(_M_X64)
            return reinterpret_cast<void*>(__readgsqword(0x60));
#elif defined(_M_IX86)
            return reinterpret_cast<void*>(__readfsdword(0x30));
#else
            return nullptr;
#endif
        }

        std::size_t ExpectedModuleNameLength(HashValue::Module Value)
        {
            switch (Value)
            {
            case HashValue::Module::Ntdll: return 9;
            case HashValue::Module::Kernel32: return 12;
            case HashValue::Module::KernelBase: return 14;
            default: return 0;
            }
        }

        std::size_t ExpectedRoutineNameLength(HashValue::Routine Value)
        {
            switch (Value)
            {
            case HashValue::Routine::NtQueryVirtualMemory: return 20;
            case HashValue::Routine::NtAllocateVirtualMemory: return 23;
            case HashValue::Routine::NtFreeVirtualMemory: return 19;
            case HashValue::Routine::NtProtectVirtualMemory: return 22;
            case HashValue::Routine::NtReadVirtualMemory: return 19;
            case HashValue::Routine::NtWriteVirtualMemory: return 20;
            case HashValue::Routine::NtQueryInformationProcess: return 25;
            case HashValue::Routine::NtQueryInformationThread: return 24;
            case HashValue::Routine::NtOpenProcess: return 13;
            case HashValue::Routine::NtCreateThreadEx: return 16;
            case HashValue::Routine::NtTerminateProcess: return 18;
            case HashValue::Routine::NtSuspendThread: return 15;
            case HashValue::Routine::NtGetContextThread: return 18;
            case HashValue::Routine::NtSetContextThread: return 18;
            case HashValue::Routine::NtCreateUserProcess: return 19;
            case HashValue::Routine::NtQueryObject: return 13;
            case HashValue::Routine::NtQueryKey: return 10;
            case HashValue::Routine::NtDuplicateObject: return 17;
            case HashValue::Routine::ZwCreateFile: return 12;
            case HashValue::Routine::ZwOpenFile: return 10;
            case HashValue::Routine::NtWriteFile: return 11;
            case HashValue::Routine::NtReadFile: return 10;
            case HashValue::Routine::NtQueryInformationFile: return 22;
            case HashValue::Routine::NtFsControlFile: return 15;
            case HashValue::Routine::NtSetInformationFile: return 20;
            case HashValue::Routine::NtDeleteFile: return 12;
            case HashValue::Routine::NtCreateSection: return 15;
            case HashValue::Routine::NtClose: return 7;
            case HashValue::Routine::NtDelayExecution: return 16;
            case HashValue::Routine::NtWaitForSingleObject: return 21;
            case HashValue::Routine::NtOpenThread: return 12;
            case HashValue::Routine::NtResumeThread: return 14;
            case HashValue::Routine::RtlCreateProcessParametersEx: return 28;
            case HashValue::Routine::RtlDestroyProcessParameters: return 27;
            default: return 0;
            }
        }

        void* GetExportRoutineAddressByHashAndLength(
            void* ModuleBase,
            std::uint32_t RoutineNameHash,
            std::size_t RoutineNameLength);

        // 以下 PEB/LDR 结构只保留当前工具函数实际读取的字段。
        // 不直接依赖 winternl.h 的完整结构，避免 SDK 版本差异和命名冲突。
        struct PebLdrData
        {
            ULONG Length;
            BOOLEAN Initialized;
            void* SsHandle;
            LIST_ENTRY InLoadOrderModuleList;
            LIST_ENTRY InMemoryOrderModuleList;
            LIST_ENTRY InInitializationOrderModuleList;
        };

        struct PebUnicodeString
        {
            USHORT Length;
            USHORT MaximumLength;
            wchar_t* Buffer;
        };

        struct PebCurrentDirectory
        {
            PebUnicodeString DosPath;
            void* Handle;
        };

        struct PebProcessParameters
        {
            ULONG MaximumLength;
            ULONG Length;
            ULONG Flags;
            ULONG DebugFlags;
            void* ConsoleHandle;
            ULONG ConsoleFlags;
            void* StandardInput;
            void* StandardOutput;
            void* StandardError;
            PebCurrentDirectory CurrentDirectory;
            PebUnicodeString DllPath;
            PebUnicodeString ImagePathName;
            PebUnicodeString CommandLine;
        };

        struct LdrDataTableEntry
        {
            LIST_ENTRY InLoadOrderLinks;
            LIST_ENTRY InMemoryOrderLinks;
            LIST_ENTRY InInitializationOrderLinks;
            void* DllBase;
            void* EntryPoint;
            ULONG SizeOfImage;
            PebUnicodeString FullDllName;
            PebUnicodeString BaseDllName;
        };

        struct Peb
        {
            BYTE Reserved1[2];
            BYTE BeingDebugged;
            BYTE Reserved2[1];
            void* Reserved3[2];
            PebLdrData* Ldr;
            PebProcessParameters* ProcessParameters;
        };

        wchar_t ToLowerWideAscii(wchar_t Value)
        {
            return Value >= L'A' && Value <= L'Z'
                ? static_cast<wchar_t>(Value + (L'a' - L'A'))
                : Value;
        }

        // 在 PEB loader 链中按 BaseDllName hash 查找模块。
        // 这里只查已加载模块，不负责加载缺失模块。
        LdrDataTableEntry* FindLoadedModuleEntry(std::uint32_t ModuleNameHash, std::size_t ModuleNameLength)
        {
            if (ModuleNameHash == 0 || ModuleNameLength == 0)
            {
                return nullptr;
            }

            auto* ProcessPeb = static_cast<Peb*>(GetCurrentPeb());
            if (ProcessPeb == nullptr || ProcessPeb->Ldr == nullptr)
            {
                return nullptr;
            }

            LIST_ENTRY* Head = &ProcessPeb->Ldr->InLoadOrderModuleList;
            for (LIST_ENTRY* Entry = Head->Flink; Entry != nullptr && Entry != Head; Entry = Entry->Flink)
            {
                auto* ModuleEntry = CONTAINING_RECORD(Entry, LdrDataTableEntry, InLoadOrderLinks);
                const PebUnicodeString& BaseName = ModuleEntry->BaseDllName;
                const std::size_t BaseNameLength = BaseName.Length / sizeof(wchar_t);

                // BaseDllName 是 PEB 中的宽字符串模块名；先比长度再比 hash，降低 32-bit hash 碰撞误匹配风险。
                if (BaseNameLength == ModuleNameLength &&
                    HashWideStringIgnoreCase(BaseName.Buffer, BaseNameLength) == ModuleNameHash)
                {
                    return ModuleEntry;
                }
            }

            return nullptr;
        }

        bool CopyPebUnicodeString(
            wchar_t* Buffer,
            std::uint32_t BufferCount,
            const PebUnicodeString& Source)
        {
            return CopyWideText(
                Buffer,
                BufferCount,
                Source.Buffer,
                Source.Length / sizeof(wchar_t));
        }

        // forwarded export 的模块名通常没有 .dll 后缀，例如 KERNELBASE.Func。
        // 这里转换成宽字符串模块名，供 PEB loader 链查找。
        bool BuildForwarderModuleName(
            const char* ModuleName,
            std::size_t ModuleNameLength,
            wchar_t* Buffer,
            std::uint32_t BufferCount)
        {
            if (ModuleName == nullptr || Buffer == nullptr || BufferCount == 0)
            {
                return false;
            }

            bool HasExtension = false;
            if (ModuleNameLength >= 4)
            {
                const char* Extension = ModuleName + ModuleNameLength - 4;
                HasExtension =
                    Extension[0] == '.' &&
                    (Extension[1] == 'd' || Extension[1] == 'D') &&
                    (Extension[2] == 'l' || Extension[2] == 'L') &&
                    (Extension[3] == 'l' || Extension[3] == 'L');
            }

            const std::size_t RequiredLength = ModuleNameLength + (HasExtension ? 0 : 4);
            if (RequiredLength + 1 > BufferCount)
            {
                return false;
            }

            for (std::size_t Index = 0; Index < ModuleNameLength; ++Index)
            {
                Buffer[Index] = static_cast<unsigned char>(ModuleName[Index]);
            }

            if (!HasExtension)
            {
                Buffer[ModuleNameLength + 0] = L'.';
                Buffer[ModuleNameLength + 1] = L'd';
                Buffer[ModuleNameLength + 2] = L'l';
                Buffer[ModuleNameLength + 3] = L'l';
            }

            Buffer[RequiredLength] = L'\0';
            return true;
        }

        void* ResolveForwardedExport(const char* ForwarderName)
        {
            if (ForwarderName == nullptr)
            {
                return nullptr;
            }

            const char* Separator = nullptr;
            for (const char* Cursor = ForwarderName; *Cursor != '\0'; ++Cursor)
            {
                if (*Cursor == '.')
                {
                    Separator = Cursor;
                    break;
                }
            }

            if (Separator == nullptr || Separator == ForwarderName || Separator[1] == '\0')
            {
                return nullptr;
            }

            wchar_t ModuleName[128] = {};
            if (!BuildForwarderModuleName(
                ForwarderName,
                static_cast<std::size_t>(Separator - ForwarderName),
                ModuleName,
                static_cast<std::uint32_t>(sizeof(ModuleName) / sizeof(ModuleName[0]))))
            {
                return nullptr;
            }

            const char* RoutineName = Separator + 1;
            if (RoutineName[0] == '#')
            {
                return nullptr;
            }

            LdrDataTableEntry* ModuleEntry = FindLoadedModuleEntry(
                HashWideStringIgnoreCase(ModuleName),
                WideStringLength(ModuleName));
            void* ModuleBase = ModuleEntry != nullptr ? ModuleEntry->DllBase : nullptr;
            return ModuleBase != nullptr
                ? GetExportRoutineAddressByHashAndLength(ModuleBase, HashAnsiString(RoutineName), StringLength(RoutineName))
                : nullptr;
        }
    }

    void* CopyMemoryRaw(void* Destination, const void* Source, std::size_t Size)
    {
        auto* DestinationBytes = static_cast<unsigned char*>(Destination);
        const auto* SourceBytes = static_cast<const unsigned char*>(Source);

        while (Size-- != 0)
        {
            *DestinationBytes++ = *SourceBytes++;
        }

        return Destination;
    }

    void* SetMemoryRaw(void* Destination, int Value, std::size_t Size)
    {
        auto* DestinationBytes = static_cast<unsigned char*>(Destination);
        const auto ByteValue = static_cast<unsigned char>(Value);

        while (Size-- != 0)
        {
            *DestinationBytes++ = ByteValue;
        }

        return Destination;
    }

    std::size_t WideStringLength(const wchar_t* Value)
    {
        if (Value == nullptr)
        {
            return 0;
        }

        const wchar_t* Cursor = Value;
        while (*Cursor != L'\0')
        {
            ++Cursor;
        }

        return static_cast<std::size_t>(Cursor - Value);
    }

    std::uint32_t HashAnsiString(const char* Value)
    {
        // FNV-1a 32-bit。PE export 名称大小写敏感，因此这里不做大小写转换。
        constexpr std::uint32_t FnvOffsetBasis = 2166136261u;
        constexpr std::uint32_t FnvPrime = 16777619u;

        if (Value == nullptr)
        {
            return 0;
        }

        std::uint32_t Hash = FnvOffsetBasis;
        while (*Value != '\0')
        {
            Hash ^= static_cast<unsigned char>(*Value);
            Hash *= FnvPrime;
            ++Value;
        }

        return Hash;
    }

    std::uint32_t HashWideStringIgnoreCase(const wchar_t* Value)
    {
        return Value != nullptr
            ? HashWideStringIgnoreCase(Value, WideStringLength(Value))
            : 0;
    }

    std::uint32_t HashWideStringIgnoreCase(const wchar_t* Value, std::size_t CharacterCount)
    {
        // FNV-1a 32-bit。模块名大小写不敏感，因此只对 ASCII 字母做大小写归一。
        constexpr std::uint32_t FnvOffsetBasis = 2166136261u;
        constexpr std::uint32_t FnvPrime = 16777619u;

        if (Value == nullptr)
        {
            return 0;
        }

        std::uint32_t Hash = FnvOffsetBasis;
        for (std::size_t Index = 0; Index < CharacterCount; ++Index)
        {
            const wchar_t LowerValue = ToLowerWideAscii(Value[Index]);
            const std::uint16_t WideValue = static_cast<std::uint16_t>(LowerValue);
            const unsigned char LowByte = static_cast<unsigned char>(WideValue & 0x00FFu);
            const unsigned char HighByte = static_cast<unsigned char>((WideValue >> 8) & 0x00FFu);

            Hash ^= LowByte;
            Hash *= FnvPrime;
            Hash ^= HighByte;
            Hash *= FnvPrime;
        }

        return Hash;
    }

    bool SafeCopy(void* Destination, const void* Source, std::size_t Size)
    {
        __try
        {
            CopyMemoryRaw(Destination, Source, Size);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool SafeReadUInt32(const void* Source, std::uint32_t* Value)
    {
        if (Value == nullptr)
        {
            return false;
        }

        std::uint32_t LocalValue = 0;
        if (!SafeCopy(&LocalValue, Source, sizeof(LocalValue)))
        {
            return false;
        }

        *Value = LocalValue;
        return true;
    }

    bool SafeReadPointer(const void* Source, void** Value)
    {
        if (Value == nullptr)
        {
            return false;
        }

        void* LocalValue = nullptr;
        if (!SafeCopy(&LocalValue, Source, sizeof(LocalValue)))
        {
            return false;
        }

        *Value = LocalValue;
        return true;
    }

    void* GetLoadedModuleBase(HashValue::Module ModuleNameHash)
    {
        LdrDataTableEntry* ModuleEntry = FindLoadedModuleEntry(
            ToHash(ModuleNameHash),
            ExpectedModuleNameLength(ModuleNameHash));
        return ModuleEntry != nullptr ? ModuleEntry->DllBase : nullptr;
    }

    bool GetCurrentDirectoryPath(wchar_t* Buffer, std::uint32_t BufferCount)
    {
        auto* ProcessPeb = static_cast<Peb*>(GetCurrentPeb());
        if (ProcessPeb == nullptr || ProcessPeb->ProcessParameters == nullptr)
        {
            return false;
        }

        return CopyPebUnicodeString(
            Buffer,
            BufferCount,
            ProcessPeb->ProcessParameters->CurrentDirectory.DosPath);
    }

    namespace
    {
        void* GetExportRoutineAddressByHashAndLength(
            void* ModuleBase,
            std::uint32_t RoutineNameHash,
            std::size_t RoutineNameLength)
        {
            if (ModuleBase == nullptr || RoutineNameHash == 0 || RoutineNameLength == 0)
            {
                return nullptr;
            }

            // 解析 PE DOS/NT header，定位 IMAGE_EXPORT_DIRECTORY。
            auto* Base = static_cast<std::uint8_t*>(ModuleBase);
            auto* DosHeader = reinterpret_cast<IMAGE_DOS_HEADER*>(Base);
            if (DosHeader->e_magic != IMAGE_DOS_SIGNATURE)
            {
                return nullptr;
            }

            auto* NtHeaders = reinterpret_cast<IMAGE_NT_HEADERS*>(Base + DosHeader->e_lfanew);
            if (NtHeaders->Signature != IMAGE_NT_SIGNATURE)
            {
                return nullptr;
            }

            const IMAGE_DATA_DIRECTORY& ExportDirectoryData =
                NtHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
            if (ExportDirectoryData.VirtualAddress == 0 || ExportDirectoryData.Size == 0)
            {
                return nullptr;
            }

            auto* ExportDirectory = reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(
                Base + ExportDirectoryData.VirtualAddress);
            auto* NameTable = reinterpret_cast<DWORD*>(Base + ExportDirectory->AddressOfNames);
            auto* OrdinalTable = reinterpret_cast<WORD*>(Base + ExportDirectory->AddressOfNameOrdinals);
            auto* FunctionTable = reinterpret_cast<DWORD*>(Base + ExportDirectory->AddressOfFunctions);

            for (DWORD Index = 0; Index < ExportDirectory->NumberOfNames; ++Index)
            {
                const char* ExportName = reinterpret_cast<const char*>(Base + NameTable[Index]);
                // ExportName 来自 PE 导出表；先比长度再比 hash，降低 32-bit hash 碰撞误匹配风险。
                if (StringLength(ExportName) != RoutineNameLength ||
                    HashAnsiString(ExportName) != RoutineNameHash)
                {
                    continue;
                }

                const WORD FunctionIndex = OrdinalTable[Index];
                const DWORD FunctionRva = FunctionTable[FunctionIndex];
                if (FunctionRva >= ExportDirectoryData.VirtualAddress &&
                    FunctionRva < ExportDirectoryData.VirtualAddress + ExportDirectoryData.Size)
                {
                    // RVA 落在 export directory 内，说明这是 forwarded export 字符串。
                    const char* ForwarderName = reinterpret_cast<const char*>(Base + FunctionRva);
                    return ResolveForwardedExport(ForwarderName);
                }

                return Base + FunctionRva;
            }

            return nullptr;
        }
    }

    void* GetExportRoutineAddressByHash(void* ModuleBase, HashValue::Routine RoutineNameHash)
    {
        return GetExportRoutineAddressByHashAndLength(
            ModuleBase,
            ToHash(RoutineNameHash),
            ExpectedRoutineNameLength(RoutineNameHash));
    }
}
