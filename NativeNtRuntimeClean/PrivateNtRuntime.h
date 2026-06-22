#ifndef NATIVE_NT_RUNTIME_CLEAN_PRIVATE_NT_RUNTIME_H
#define NATIVE_NT_RUNTIME_CLEAN_PRIVATE_NT_RUNTIME_H

#include "NtTypes.h"

// 私有 Nt runtime。
// 负责初始化 routine 表、生成私有 syscall stub、维护全局可调用入口。
namespace NativeNt::Internal
{
    // 初始化后，PrivateNtApi.cpp 中的 NtXxx/ZwXxx 包装函数才可以调用。
    bool InitializeRuntime();
    void ShutdownRuntime();
    bool IsRuntimeInitialized();

    // 按 RoutineId 获取生成好的私有 stub 地址。
    void* GetRoutine(RoutineId Id);
    std::uint32_t GetRoutineHash(RoutineId Id);
}

#endif
