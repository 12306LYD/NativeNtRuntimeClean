#ifndef NATIVE_CLEAN_UTILS_H
#define NATIVE_CLEAN_UTILS_H

#include <cstddef>
#include <cstdint>

// 预计算 hash 常量。
//
// 这里有两套 hash 输入规则，不能混用：
// 1. Module hash:
//    - 输入是 PEB Ldr 里的 BaseDllName，例如 L"ntdll.dll"。
//    - BaseDllName 是宽字符串，因此按 UTF-16/wchar_t 字节参与 FNV-1a。
//    - 模块名匹配按 Windows loader 语义处理，ASCII 字母大小写不敏感。
//    - 新增模块常量时，应使用 HashWideStringIgnoreCase(L"xxx.dll") 的结果。
//
// 2. Routine hash:
//    - 输入是 PE Export Table 里的导出名，例如 "NtCreateFile"。
//    - Export name 是 ANSI 字符串，因此按 char 字节参与 FNV-1a。
//    - 导出名大小写敏感，不能把 "NtCreateFile" 和 "ntcreatefile" 当成同一个名字。
//    - 新增函数常量时，应使用 HashAnsiString("ExportName") 的结果。
//
// 如果 hash 算法或大小写规则发生变化，这里的所有常量都必须重新生成。
namespace HashValue
{
    enum class Module : std::uint32_t
    {
        Ntdll = 0x1CDE56F9,
        Kernel32 = 0xC705800D,
        KernelBase = 0xEDB36C29,
    };

    enum class Routine : std::uint32_t
    {
        NtQueryVirtualMemory = 0xBE4E761F,
        NtAllocateVirtualMemory = 0xCA67B978,
        NtFreeVirtualMemory = 0xB51CC567,
        NtProtectVirtualMemory = 0xBD799926,
        NtReadVirtualMemory = 0x6E2A0391,
        NtWriteVirtualMemory = 0x43E32F32,
        NtQueryInformationProcess = 0xEA2DDA8A,
        NtQueryInformationThread = 0x0C06E4E1,
        NtOpenProcess = 0x5EA49A38,
        NtCreateThreadEx = 0xED0594DA,
        NtTerminateProcess = 0x1F2F8E87,
        NtSuspendThread = 0x7D8DDCB1,
        NtGetContextThread = 0x65ECAF30,
        NtSetContextThread = 0xEA61D9E4,
        NtCreateUserProcess = 0x116893E9,
        NtQueryObject = 0x254FA59A,
        NtQueryKey = 0x4DDC5FCC,
        NtDuplicateObject = 0x859D7997,
        ZwCreateFile = 0x7AE458EC,
        ZwOpenFile = 0xE37898C8,
        NtWriteFile = 0xF67464E4,
        NtReadFile = 0xA9E25A1D,
        NtQueryInformationFile = 0x07B62EF3,
        NtFsControlFile = 0xA3449C6B,
        NtSetInformationFile = 0x723A0A33,
        NtDeleteFile = 0x475D514A,
        NtCreateSection = 0x3C59F362,
        NtClose = 0x6B372C05,
        NtDelayExecution = 0xD856E554,
        NtWaitForSingleObject = 0xB073C52E,
        NtOpenThread = 0x6C58330B,
        NtResumeThread = 0xE06437FC,
        RtlCreateProcessParametersEx = 0x2DFC830F,
        RtlDestroyProcessParameters = 0x552E48C2,
    };

    // runtime 内部 routine 表 ID，由 PrivateNtRuntime.cpp 的 RoutineDescriptors 显式映射到导出 hash。
    enum class RoutineId : std::uint32_t
    {
        QueryVirtualMemory = 0,
        AllocateVirtualMemory,
        FreeVirtualMemory,
        ProtectVirtualMemory,
        ReadVirtualMemory,
        WriteVirtualMemory,
        QueryInformationProcess,
        QueryInformationThread,
        OpenProcess,
        CreateThreadEx,
        TerminateProcess,
        SuspendThread,
        GetContextThread,
        SetContextThread,
        CreateUserProcess,
        QueryObject,
        QueryKey,
        DuplicateObject,
        ZwCreateFile,
        ZwOpenFile,
        WriteFile,
        ReadFile,
        QueryInformationFile,
        FsControlFile,
        SetInformationFile,
        DeleteFileRoutine,
        CreateSection,
        Close,
        DelayExecution,
        WaitForSingleObject,
        OpenThread,
        ResumeThread,
        Count,
    };


}

// 通用工具层。
// 这里放不依赖 Win32 API 的基础能力：内存/字符串操作、PEB 遍历、PE export 解析 Hash计算.....
// 自实现基础内存/字符串函数，避免 runtime 初始化阶段再调用 CRT/Win32 包装。
namespace Utily
{
    
    wchar_t ToLowerWideAscii(wchar_t Value);

    uint32_t ToHash(HashValue::Module Value);

    uint32_t ToHash(HashValue::Routine Value);

    //计算函数名称的hash接口
    uint32_t HashAnsiString(const char* Value);

    //计算模块名称的hash接口
    uint32_t HashWideStringIgnoreCase(const wchar_t* Value);
    uint32_t HashWideStringIgnoreCase(const wchar_t* Value, std::size_t CharacterCount);

    // 复制一段原始内存。
    // 使用场景：生成 syscall stub、复制立即数、替代 memcpy。
    void* CopyMemoryRaw(void* Destination, const void* Source, std::size_t Size);

    // 设置一段原始内存。
    // 使用场景：初始化 runtime 状态、填充可执行页、替代 memset。
    void* SetMemoryRaw(void* Destination, int Value, std::size_t Size);

    // 计算宽字符串长度，不包含结尾 L'\0'。
    // 使用场景：处理模块名、路径、PEB 中复制出来的宽字符串。
    size_t WideStringLength(const wchar_t* Value);

    //计算字符串长度
    size_t StringLength(const char* Value);

    // 带 SEH 保护的内存复制。
    // 使用场景：读取可能无效的进程内地址，避免访问异常直接导致进程崩溃。
    bool SafeCopy(void* Destination, const void* Source, std::size_t Size);

    // 带 SEH 保护读取 32 位整数。
    // 使用场景：解析可能被修改或不可读的指令/PE 数据时做防御式读取。
    bool SafeReadUInt32(const void* Source, std::uint32_t* Value);

    // 带 SEH 保护读取指针。
    // 使用场景：解析跳转槽、PEB/Ldr 链、间接地址时做防御式读取。
    bool SafeReadPointer(const void* Source, void** Value);

    //宽字节字符串拷贝
    bool CopyWideText(wchar_t* Destination, uint32_t DestinationCount, const wchar_t* Source, size_t SourceLength);

 
}



#endif


