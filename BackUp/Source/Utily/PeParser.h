#ifndef NATIVE_PE_PARSER_H
#define NATIVE_PE_PARSER_H


#include <Windows.h>
#include <intrin.h>

#include"Utily.h"

namespace Parser {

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

}



namespace Parser
{
    //获取Peb地址
    void* GetCurrentPeb();

    //根据hash获取模块名称长度
    size_t ExpectedModuleNameLength(HashValue::Module Value);

    //根据hash获取函数名称长度
    size_t ExpectedRoutineNameLength(HashValue::Routine Value);

    // 在 PEB loader 链中按 BaseDllName hash 查找模块。
    // 这里只查已加载模块，不负责加载缺失模块。
    LdrDataTableEntry* FindLoadedModuleEntry(std::uint32_t ModuleNameHash, std::size_t ModuleNameLength);

    // forwarded export 的模块名通常没有 .dll 后缀，例如 KERNELBASE.Func。
    // 这里转换成宽字符串模块名，供 PEB loader 链查找。
    bool BuildForwarderModuleName(const char* ModuleName, size_t ModuleNameLength, wchar_t* Buffer, uint32_t BufferCount);
        
    //获取forwarded export 字符串 对应函数的地址 
    void* ResolveForwardedExport(const char* ForwarderName);
        

    //从指定模块中根据名称hash 长度 获取对应函数地址
    void* GetExportRoutineAddressByHashAndLength(void* ModuleBase, uint32_t RoutineNameHash, size_t RoutineNameLength);
        
        
    // 按模块名 hash 从 PEB Ldr 链中查找已加载模块基址。
    // 使用场景：替代 GetModuleHandleW，例如传入 HashValue::Module::Ntdll。
    void* GetLoadedModuleBase(HashValue::Module ModuleNameHash);


    // PE export table 解析。支持普通导出名和已加载模块范围内的 forwarded export。
    // 只按函数名 hash 匹配导出项，不做字符串二次确认；调用方需要接受 hash 碰撞风险。
    // 使用场景：运行时只保存预计算 hash，不保存明文函数名。
    void* GetExportRoutineAddressByHash(void* ModuleBase, HashValue::Routine RoutineNameHash);

}





#endif



