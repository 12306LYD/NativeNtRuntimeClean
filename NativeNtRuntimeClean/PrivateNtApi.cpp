#include "PrivateNtApi.h"

#include "PrivateNtRuntime.h"

// PrivateNtApi.cpp 是对外调用层的薄封装。
// 每个 NtXxx/ZwXxx 函数只做两件事：
// 1. 从 PrivateNtRuntime 的 routine 表取出对应私有 stub。
// 2. 按原始 Nt 函数签名转型并调用。
namespace NativeNt
{
    namespace
    {
        // RoutineId 和函数指针类型必须匹配，否则参数调用约定会错误。
        template <typename FunctionType>
        FunctionType GetTypedRoutine(RoutineId Id)
        {
            return reinterpret_cast<FunctionType>(Internal::GetRoutine(Id));
        }

        bool CanCallRuntime()
        {
            return Internal::IsRuntimeInitialized();
        }
    }

    // 初始化入口。用户代码需要先调用 Initialize，runtime 才会生成所有私有 Nt stub。
    bool Initialize()
    {
        return Internal::InitializeRuntime();
    }

    void Shutdown()
    {
        Internal::ShutdownRuntime();
    }

    bool IsInitialized()
    {
        return Internal::IsRuntimeInitialized();
    }

    NtStatus NtQueryVirtualMemory(
        HANDLE ProcessHandle,
        const void* BaseAddress,
        MEMORY_INFORMATION_CLASS InformationClass,
        void* Information,
        SIZE_T InformationLength,
        SIZE_T* ReturnLength)
    {
        const auto Function = GetTypedRoutine<NtQueryVirtualMemoryPtr>(RoutineId::QueryVirtualMemory);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, BaseAddress, InformationClass, Information, InformationLength, ReturnLength)
            : StatusNotInitialized;
    }

    NtStatus NtAllocateVirtualMemory(
        HANDLE ProcessHandle,
        void** BaseAddress,
        ULONG_PTR ZeroBits,
        SIZE_T* RegionSize,
        ULONG AllocationType,
        ULONG Protect)
    {
        const auto Function = GetTypedRoutine<NtAllocateVirtualMemoryPtr>(RoutineId::AllocateVirtualMemory);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, BaseAddress, ZeroBits, RegionSize, AllocationType, Protect)
            : StatusNotInitialized;
    }

    NtStatus NtFreeVirtualMemory(
        HANDLE ProcessHandle,
        void** BaseAddress,
        SIZE_T* RegionSize,
        ULONG FreeType)
    {
        const auto Function = GetTypedRoutine<NtFreeVirtualMemoryPtr>(RoutineId::FreeVirtualMemory);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, BaseAddress, RegionSize, FreeType)
            : StatusNotInitialized;
    }

    NtStatus NtProtectVirtualMemory(
        HANDLE ProcessHandle,
        void** BaseAddress,
        SIZE_T* RegionSize,
        ULONG NewProtect,
        ULONG* OldProtect)
    {
        const auto Function = GetTypedRoutine<NtProtectVirtualMemoryPtr>(RoutineId::ProtectVirtualMemory);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, BaseAddress, RegionSize, NewProtect, OldProtect)
            : StatusNotInitialized;
    }

    NtStatus NtReadVirtualMemory(
        HANDLE ProcessHandle,
        void* BaseAddress,
        void* Buffer,
        SIZE_T Size,
        SIZE_T* BytesRead)
    {
        const auto Function = GetTypedRoutine<NtReadVirtualMemoryPtr>(RoutineId::ReadVirtualMemory);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, BaseAddress, Buffer, Size, BytesRead)
            : StatusNotInitialized;
    }

    NtStatus NtWriteVirtualMemory(
        HANDLE ProcessHandle,
        void* BaseAddress,
        const void* Buffer,
        SIZE_T Size,
        SIZE_T* BytesWritten)
    {
        const auto Function = GetTypedRoutine<NtWriteVirtualMemoryPtr>(RoutineId::WriteVirtualMemory);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, BaseAddress, Buffer, Size, BytesWritten)
            : StatusNotInitialized;
    }

    NtStatus NtQueryInformationProcess(
        HANDLE ProcessHandle,
        PROCESSINFOCLASS InformationClass,
        void* Information,
        ULONG InformationLength,
        ULONG* ReturnLength)
    {
        const auto Function = GetTypedRoutine<NtQueryInformationProcessPtr>(RoutineId::QueryInformationProcess);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, InformationClass, Information, InformationLength, ReturnLength)
            : StatusNotInitialized;
    }

    NtStatus NtQueryInformationThread(
        HANDLE ThreadHandle,
        THREADINFOCLASS InformationClass,
        void* Information,
        ULONG InformationLength,
        ULONG* ReturnLength)
    {
        const auto Function = GetTypedRoutine<NtQueryInformationThreadPtr>(RoutineId::QueryInformationThread);
        return CanCallRuntime() && Function
            ? Function(ThreadHandle, InformationClass, Information, InformationLength, ReturnLength)
            : StatusNotInitialized;
    }

    NtStatus NtOpenProcess(
        HANDLE* ProcessHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        ClientId* ClientIdValue)
    {
        const auto Function = GetTypedRoutine<NtOpenProcessPtr>(RoutineId::OpenProcess);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, DesiredAccess, ObjectAttributesValue, ClientIdValue)
            : StatusNotInitialized;
    }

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
        void* AttributeList)
    {
        const auto Function = GetTypedRoutine<NtCreateThreadExPtr>(RoutineId::CreateThreadEx);
        return CanCallRuntime() && Function
            ? Function(ThreadHandle, DesiredAccess, ObjectAttributesValue, ProcessHandle, StartRoutine, Argument, CreateFlags, ZeroBits, StackSize, MaximumStackSize, AttributeList)
            : StatusNotInitialized;
    }

    NtStatus NtTerminateProcess(
        HANDLE ProcessHandle,
        NtStatus ExitStatus)
    {
        const auto Function = GetTypedRoutine<NtTerminateProcessPtr>(RoutineId::TerminateProcess);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, ExitStatus)
            : StatusNotInitialized;
    }

    NtStatus NtSuspendThread(
        HANDLE ThreadHandle,
        ULONG* PreviousSuspendCount)
    {
        const auto Function = GetTypedRoutine<NtSuspendThreadPtr>(RoutineId::SuspendThread);
        return CanCallRuntime() && Function
            ? Function(ThreadHandle, PreviousSuspendCount)
            : StatusNotInitialized;
    }

    NtStatus NtGetContextThread(
        HANDLE ThreadHandle,
        CONTEXT* ThreadContext)
    {
        const auto Function = GetTypedRoutine<NtGetContextThreadPtr>(RoutineId::GetContextThread);
        return CanCallRuntime() && Function
            ? Function(ThreadHandle, ThreadContext)
            : StatusNotInitialized;
    }

    NtStatus NtSetContextThread(
        HANDLE ThreadHandle,
        CONTEXT* ThreadContext)
    {
        const auto Function = GetTypedRoutine<NtSetContextThreadPtr>(RoutineId::SetContextThread);
        return CanCallRuntime() && Function
            ? Function(ThreadHandle, ThreadContext)
            : StatusNotInitialized;
    }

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
        PsAttributeList* AttributeList)
    {
        const auto Function = GetTypedRoutine<NtCreateUserProcessPtr>(RoutineId::CreateUserProcess);
        return CanCallRuntime() && Function
            ? Function(ProcessHandle, ThreadHandle, ProcessDesiredAccess, ThreadDesiredAccess, ProcessObjectAttributes, ThreadObjectAttributes, ProcessFlags, ThreadFlags, ProcessParameters, CreateInfo, AttributeList)
            : StatusNotInitialized;
    }

    NtStatus NtQueryObject(
        HANDLE Handle,
        OBJECT_INFORMATION_CLASS InformationClass,
        void* Information,
        ULONG InformationLength,
        ULONG* ReturnLength)
    {
        const auto Function = GetTypedRoutine<NtQueryObjectPtr>(RoutineId::QueryObject);
        return CanCallRuntime() && Function
            ? Function(Handle, InformationClass, Information, InformationLength, ReturnLength)
            : StatusNotInitialized;
    }

    NtStatus NtQueryKey(
        HANDLE KeyHandle,
        ULONG InformationClass,
        void* Information,
        ULONG InformationLength,
        ULONG* ReturnLength)
    {
        const auto Function = GetTypedRoutine<NtQueryKeyPtr>(RoutineId::QueryKey);
        return CanCallRuntime() && Function
            ? Function(KeyHandle, InformationClass, Information, InformationLength, ReturnLength)
            : StatusNotInitialized;
    }

    NtStatus NtDuplicateObject(
        HANDLE SourceProcessHandle,
        HANDLE SourceHandle,
        HANDLE TargetProcessHandle,
        HANDLE* TargetHandle,
        ACCESS_MASK DesiredAccess,
        ULONG HandleAttributes,
        ULONG Options)
    {
        const auto Function = GetTypedRoutine<NtDuplicateObjectPtr>(RoutineId::DuplicateObject);
        return CanCallRuntime() && Function
            ? Function(SourceProcessHandle, SourceHandle, TargetProcessHandle, TargetHandle, DesiredAccess, HandleAttributes, Options)
            : StatusNotInitialized;
    }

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
        ULONG EaLength)
    {
        const auto Function = GetTypedRoutine<ZwCreateFilePtr>(RoutineId::ZwCreateFile);
        return CanCallRuntime() && Function
            ? Function(FileHandle, DesiredAccess, ObjectAttributesValue, IoStatus, AllocationSize, FileAttributes, ShareAccess, CreateDisposition, CreateOptions, EaBuffer, EaLength)
            : StatusNotInitialized;
    }

    NtStatus ZwOpenFile(
        HANDLE* FileHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        IoStatusBlock* IoStatus,
        ULONG ShareAccess,
        ULONG OpenOptions)
    {
        const auto Function = GetTypedRoutine<ZwOpenFilePtr>(RoutineId::ZwOpenFile);
        return CanCallRuntime() && Function
            ? Function(FileHandle, DesiredAccess, ObjectAttributesValue, IoStatus, ShareAccess, OpenOptions)
            : StatusNotInitialized;
    }

    NtStatus NtWriteFile(
        HANDLE FileHandle,
        HANDLE Event,
        IoApcRoutine ApcRoutine,
        void* ApcContext,
        IoStatusBlock* IoStatus,
        const void* Buffer,
        ULONG Length,
        LARGE_INTEGER* ByteOffset,
        ULONG* Key)
    {
        const auto Function = GetTypedRoutine<NtWriteFilePtr>(RoutineId::WriteFile);
        return CanCallRuntime() && Function
            ? Function(FileHandle, Event, ApcRoutine, ApcContext, IoStatus, Buffer, Length, ByteOffset, Key)
            : StatusNotInitialized;
    }

    NtStatus NtReadFile(
        HANDLE FileHandle,
        HANDLE Event,
        IoApcRoutine ApcRoutine,
        void* ApcContext,
        IoStatusBlock* IoStatus,
        void* Buffer,
        ULONG Length,
        LARGE_INTEGER* ByteOffset,
        ULONG* Key)
    {
        const auto Function = GetTypedRoutine<NtReadFilePtr>(RoutineId::ReadFile);
        return CanCallRuntime() && Function
            ? Function(FileHandle, Event, ApcRoutine, ApcContext, IoStatus, Buffer, Length, ByteOffset, Key)
            : StatusNotInitialized;
    }

    NtStatus NtQueryInformationFile(
        HANDLE FileHandle,
        IoStatusBlock* IoStatus,
        void* FileInformation,
        ULONG Length,
        FILE_INFORMATION_CLASS FileInformationClass)
    {
        const auto Function = GetTypedRoutine<NtQueryInformationFilePtr>(RoutineId::QueryInformationFile);
        return CanCallRuntime() && Function
            ? Function(FileHandle, IoStatus, FileInformation, Length, FileInformationClass)
            : StatusNotInitialized;
    }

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
        ULONG OutputBufferLength)
    {
        const auto Function = GetTypedRoutine<NtFsControlFilePtr>(RoutineId::FsControlFile);
        return CanCallRuntime() && Function
            ? Function(FileHandle, Event, ApcRoutine, ApcContext, IoStatus, FsControlCode, InputBuffer, InputBufferLength, OutputBuffer, OutputBufferLength)
            : StatusNotInitialized;
    }

    NtStatus NtSetInformationFile(
        HANDLE FileHandle,
        IoStatusBlock* IoStatus,
        void* FileInformation,
        ULONG Length,
        FILE_INFORMATION_CLASS FileInformationClass)
    {
        const auto Function = GetTypedRoutine<NtSetInformationFilePtr>(RoutineId::SetInformationFile);
        return CanCallRuntime() && Function
            ? Function(FileHandle, IoStatus, FileInformation, Length, FileInformationClass)
            : StatusNotInitialized;
    }

    NtStatus NtDeleteFile(
        ObjectAttributes* ObjectAttributesValue)
    {
        const auto Function = GetTypedRoutine<NtDeleteFilePtr>(RoutineId::DeleteFileRoutine);
        return CanCallRuntime() && Function
            ? Function(ObjectAttributesValue)
            : StatusNotInitialized;
    }

    NtStatus NtCreateSection(
        HANDLE* SectionHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        LARGE_INTEGER* MaximumSize,
        ULONG SectionPageProtection,
        ULONG AllocationAttributes,
        HANDLE FileHandle)
    {
        const auto Function = GetTypedRoutine<NtCreateSectionPtr>(RoutineId::CreateSection);
        return CanCallRuntime() && Function
            ? Function(SectionHandle, DesiredAccess, ObjectAttributesValue, MaximumSize, SectionPageProtection, AllocationAttributes, FileHandle)
            : StatusNotInitialized;
    }

    NtStatus NtClose(HANDLE Handle)
    {
        const auto Function = GetTypedRoutine<NtClosePtr>(RoutineId::Close);
        return CanCallRuntime() && Function
            ? Function(Handle)
            : StatusNotInitialized;
    }

    NtStatus NtDelayExecution(
        BOOLEAN Alertable,
        LARGE_INTEGER* DelayInterval)
    {
        const auto Function = GetTypedRoutine<NtDelayExecutionPtr>(RoutineId::DelayExecution);
        return CanCallRuntime() && Function
            ? Function(Alertable, DelayInterval)
            : StatusNotInitialized;
    }

    NtStatus NtWaitForSingleObject(
        HANDLE Handle,
        BOOLEAN Alertable,
        LARGE_INTEGER* Timeout)
    {
        const auto Function = GetTypedRoutine<NtWaitForSingleObjectPtr>(RoutineId::WaitForSingleObject);
        return CanCallRuntime() && Function
            ? Function(Handle, Alertable, Timeout)
            : StatusNotInitialized;
    }

    NtStatus NtOpenThread(
        HANDLE* ThreadHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        ClientId* ClientIdValue)
    {
        const auto Function = GetTypedRoutine<NtOpenThreadPtr>(RoutineId::OpenThread);
        return CanCallRuntime() && Function
            ? Function(ThreadHandle, DesiredAccess, ObjectAttributesValue, ClientIdValue)
            : StatusNotInitialized;
    }

    NtStatus NtResumeThread(
        HANDLE ThreadHandle,
        ULONG* SuspendCount)
    {
        const auto Function = GetTypedRoutine<NtResumeThreadPtr>(RoutineId::ResumeThread);
        return CanCallRuntime() && Function
            ? Function(ThreadHandle, SuspendCount)
            : StatusNotInitialized;
    }

}
