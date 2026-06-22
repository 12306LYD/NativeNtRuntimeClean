#ifndef NATIVE_NT_RUNTIME_CLEAN_NT_STUB_BUILDER_H
#define NATIVE_NT_RUNTIME_CLEAN_NT_STUB_BUILDER_H

#include <cstddef>
#include <cstdint>

// Nt stub 生成层。
// 输入 ntdll 中某个 Nt/Zw 导出入口，提取 syscall id，然后在调用方提供的内存中生成私有 syscall stub。
namespace NativeNt::Internal
{
    // 每个私有 stub 固定占用 64 字节，便于 runtime 用连续内存保存 routine table。
    constexpr std::size_t PrivateStubSize = 64;

    struct StubBuildResult
    {
        bool Succeeded;
        std::size_t BytesWritten;
    };

    // Destination 必须指向可写内存；调用方负责后续把页面保护改成可执行。
    StubBuildResult BuildPrivateNtStub(void* Destination, const void* NtdllEntry);
}

#endif
