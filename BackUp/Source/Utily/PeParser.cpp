
#include"PeParser.h"

void* Parser::GetCurrentPeb()
{
#if defined(_M_X64)
    return reinterpret_cast<void*>(__readgsqword(0x60));
#elif defined(_M_IX86)
    return reinterpret_cast<void*>(__readfsdword(0x30));
#else
    return nullptr;
#endif
}

size_t Parser::ExpectedModuleNameLength(HashValue::Module Value)
{
    switch (Value)
    {
    case HashValue::Module::Ntdll: return 9;
    case HashValue::Module::Kernel32: return 12;
    case HashValue::Module::KernelBase: return 14;
    default: return 0;
    }
    
}

size_t Parser::ExpectedRoutineNameLength(HashValue::Routine Value)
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

Parser::LdrDataTableEntry* Parser::FindLoadedModuleEntry(std::uint32_t ModuleNameHash, std::size_t ModuleNameLength)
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
            Utily::HashWideStringIgnoreCase(BaseName.Buffer, BaseNameLength) == ModuleNameHash)
        {
            return ModuleEntry;
        }
    }
    return nullptr;
}

bool Parser::BuildForwarderModuleName(const char* ModuleName, size_t ModuleNameLength, wchar_t* Buffer, uint32_t BufferCount)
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

void* Parser::ResolveForwardedExport(const char* ForwarderName)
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
        Utily::HashWideStringIgnoreCase(ModuleName),
        Utily::WideStringLength(ModuleName));
    void* ModuleBase = ModuleEntry != nullptr ? ModuleEntry->DllBase : nullptr;
    return ModuleBase != nullptr
        ? GetExportRoutineAddressByHashAndLength(ModuleBase, Utily::HashAnsiString(RoutineName), Utily::StringLength(RoutineName))
        : nullptr;
   
}

void* Parser::GetExportRoutineAddressByHashAndLength(void* ModuleBase, uint32_t RoutineNameHash, size_t RoutineNameLength)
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
        if (Utily::StringLength(ExportName) != RoutineNameLength ||
            Utily::HashAnsiString(ExportName) != RoutineNameHash)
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

void* Parser::GetLoadedModuleBase(HashValue::Module ModuleNameHash)
{
    LdrDataTableEntry* ModuleEntry = FindLoadedModuleEntry(
        Utily::ToHash(ModuleNameHash),
        ExpectedModuleNameLength(ModuleNameHash));
    return ModuleEntry != nullptr ? ModuleEntry->DllBase : nullptr;
}

void* Parser::GetExportRoutineAddressByHash(void* ModuleBase, HashValue::Routine RoutineNameHash)
{

    return GetExportRoutineAddressByHashAndLength(
        ModuleBase,
        Utily::ToHash(RoutineNameHash),
        ExpectedRoutineNameLength(RoutineNameHash));

   
}
