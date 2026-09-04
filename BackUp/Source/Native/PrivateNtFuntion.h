#ifndef NATIVE_NT_RUNTIME_CLEAN_PRIVATE_NT_API_H
#define NATIVE_NT_RUNTIME_CLEAN_PRIVATE_NT_API_H

#include "NtTypes.h"

// 对外 Nt API 层。
// 这里的函数名和 Nt/Zw 原始接口保持一致，内部实际调用 PrivateNtRuntime 生成的私有 syscall stub。
namespace NativeNt
{
    // 初始化/释放私有 Nt runtime。调用任何 NtXxx/ZwXxx 前需要先 Initialize。
    bool Initialize();
    void Shutdown();
    bool IsInitialized();

    NtStatus NtQueryVirtualMemory(
        HANDLE ProcessHandle,
        const void* BaseAddress,
        MEMORY_INFORMATION_CLASS InformationClass,
        void* Information,
        SIZE_T InformationLength,
        SIZE_T* ReturnLength);

    NtStatus NtAllocateVirtualMemory(
        HANDLE ProcessHandle,
        void** BaseAddress,
        ULONG_PTR ZeroBits,
        SIZE_T* RegionSize,
        ULONG AllocationType,
        ULONG Protect);

    NtStatus NtFreeVirtualMemory(
        HANDLE ProcessHandle,
        void** BaseAddress,
        SIZE_T* RegionSize,
        ULONG FreeType);

    NtStatus NtProtectVirtualMemory(
        HANDLE ProcessHandle,
        void** BaseAddress,
        SIZE_T* RegionSize,
        ULONG NewProtect,
        ULONG* OldProtect);

    NtStatus NtReadVirtualMemory(
        HANDLE ProcessHandle,
        void* BaseAddress,
        void* Buffer,
        SIZE_T Size,
        SIZE_T* BytesRead);

    NtStatus NtWriteVirtualMemory(
        HANDLE ProcessHandle,
        void* BaseAddress,
        const void* Buffer,
        SIZE_T Size,
        SIZE_T* BytesWritten);

    NtStatus NtQueryInformationProcess(
        HANDLE ProcessHandle,
        PROCESSINFOCLASS InformationClass,
        void* Information,
        ULONG InformationLength,
        ULONG* ReturnLength);

    NtStatus NtQueryInformationThread(
        HANDLE ThreadHandle,
        THREADINFOCLASS InformationClass,
        void* Information,
        ULONG InformationLength,
        ULONG* ReturnLength);

    NtStatus NtOpenProcess(
        HANDLE* ProcessHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        ClientId* ClientIdValue);

    NtStatus NtCreateThreadEx(
        HANDLE* ThreadHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        HANDLE ProcessHandle,
        void* StartRoutine,
        void* Argument,
        ULONG CreateFlags,
        SIZE_T ZeroBits,
        SIZE_T StackSize,
        SIZE_T MaximumStackSize,
        void* AttributeList);

    NtStatus NtTerminateProcess(
        HANDLE ProcessHandle,
        NtStatus ExitStatus);

    NtStatus NtSuspendThread(
        HANDLE ThreadHandle,
        ULONG* PreviousSuspendCount);

    NtStatus NtGetContextThread(
        HANDLE ThreadHandle,
        CONTEXT* ThreadContext);

    NtStatus NtSetContextThread(
        HANDLE ThreadHandle,
        CONTEXT* ThreadContext);

    NtStatus NtCreateUserProcess(
        HANDLE* ProcessHandle,
        HANDLE* ThreadHandle,
        ACCESS_MASK ProcessDesiredAccess,
        ACCESS_MASK ThreadDesiredAccess,
        ObjectAttributes* ProcessObjectAttributes,
        ObjectAttributes* ThreadObjectAttributes,
        ULONG ProcessFlags,
        ULONG ThreadFlags,
        PRTL_USER_PROCESS_PARAMETERS ProcessParameters,
        PsCreateInfo* CreateInfo,
        PsAttributeList* AttributeList);

    NtStatus NtQueryObject(
        HANDLE Handle,
        OBJECT_INFORMATION_CLASS InformationClass,
        void* Information,
        ULONG InformationLength,
        ULONG* ReturnLength);

    NtStatus NtQueryKey(
        HANDLE KeyHandle,
        ULONG InformationClass,
        void* Information,
        ULONG InformationLength,
        ULONG* ReturnLength);

    NtStatus NtDuplicateObject(
        HANDLE SourceProcessHandle,
        HANDLE SourceHandle,
        HANDLE TargetProcessHandle,
        HANDLE* TargetHandle,
        ACCESS_MASK DesiredAccess,
        ULONG HandleAttributes,
        ULONG Options);

    NtStatus ZwCreateFile(
        HANDLE* FileHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        IoStatusBlock* IoStatus,
        LARGE_INTEGER* AllocationSize,
        ULONG FileAttributes,
        ULONG ShareAccess,
        ULONG CreateDisposition,
        ULONG CreateOptions,
        void* EaBuffer,
        ULONG EaLength);

    NtStatus ZwOpenFile(
        HANDLE* FileHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        IoStatusBlock* IoStatus,
        ULONG ShareAccess,
        ULONG OpenOptions);

    NtStatus NtWriteFile(
        HANDLE FileHandle,
        HANDLE Event,
        IoApcRoutine ApcRoutine,
        void* ApcContext,
        IoStatusBlock* IoStatus,
        const void* Buffer,
        ULONG Length,
        LARGE_INTEGER* ByteOffset,
        ULONG* Key);

    NtStatus NtReadFile(
        HANDLE FileHandle,
        HANDLE Event,
        IoApcRoutine ApcRoutine,
        void* ApcContext,
        IoStatusBlock* IoStatus,
        void* Buffer,
        ULONG Length,
        LARGE_INTEGER* ByteOffset,
        ULONG* Key);

    NtStatus NtQueryInformationFile(
        HANDLE FileHandle,
        IoStatusBlock* IoStatus,
        void* FileInformation,
        ULONG Length,
        FILE_INFORMATION_CLASS FileInformationClass);

    NtStatus NtFsControlFile(
        HANDLE FileHandle,
        HANDLE Event,
        IoApcRoutine ApcRoutine,
        void* ApcContext,
        IoStatusBlock* IoStatus,
        ULONG FsControlCode,
        const void* InputBuffer,
        ULONG InputBufferLength,
        void* OutputBuffer,
        ULONG OutputBufferLength);

    NtStatus NtSetInformationFile(
        HANDLE FileHandle,
        IoStatusBlock* IoStatus,
        void* FileInformation,
        ULONG Length,
        FILE_INFORMATION_CLASS FileInformationClass);

    NtStatus NtDeleteFile(
        ObjectAttributes* ObjectAttributesValue);

    NtStatus NtCreateSection(
        HANDLE* SectionHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        LARGE_INTEGER* MaximumSize,
        ULONG SectionPageProtection,
        ULONG AllocationAttributes,
        HANDLE FileHandle);

    NtStatus NtClose(HANDLE Handle);

    NtStatus NtDelayExecution(
        BOOLEAN Alertable,
        LARGE_INTEGER* DelayInterval);

    NtStatus NtWaitForSingleObject(
        HANDLE Handle,
        BOOLEAN Alertable,
        LARGE_INTEGER* Timeout);

    NtStatus NtOpenThread(
        HANDLE* ThreadHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        ClientId* ClientIdValue);

    NtStatus NtResumeThread(
        HANDLE ThreadHandle,
        ULONG* SuspendCount);
}

#endif

