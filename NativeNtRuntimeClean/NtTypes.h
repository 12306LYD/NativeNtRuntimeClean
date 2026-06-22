#ifndef NATIVE_NT_RUNTIME_CLEAN_NT_TYPES_H
#define NATIVE_NT_RUNTIME_CLEAN_NT_TYPES_H

#include <Windows.h>
#include <winternl.h>

#include <cstddef>
#include <cstdint>

// 本文件只放 Nt 层需要的基础类型、枚举、函数指针声明。
// 这些定义尽量保持和 Windows/NT 原始命名一致，只是放进 NativeNt 命名空间，避免和 SDK/WDK 头文件冲突。
namespace NativeNt
{
    // NTSTATUS 和 IO APC 这里只保留本项目实际需要的最小定义。
    using NtStatus = LONG;
    using IoApcRoutine = void*;

    // 常用状态码。带 VALUE 后缀的是原始数值名，下面的短名用于当前项目内部返回。
    constexpr NtStatus STATUS_SUCCESS_VALUE = 0x00000000L;
    constexpr NtStatus STATUS_NOT_INITIALIZED_VALUE = static_cast<NtStatus>(0xC0000002L);
    constexpr NtStatus STATUS_UNSUCCESSFUL_VALUE = static_cast<NtStatus>(0xC0000001L);
    constexpr NtStatus STATUS_TIMEOUT_VALUE = 0x00000102L;
    constexpr NtStatus STATUS_PENDING_VALUE = 0x00000103L;

    constexpr NtStatus StatusSuccess = STATUS_SUCCESS_VALUE;
    constexpr NtStatus StatusNotInitialized = STATUS_NOT_INITIALIZED_VALUE;
    constexpr NtStatus StatusUnsuccessful = STATUS_UNSUCCESSFUL_VALUE;
    constexpr NtStatus StatusTimeout = STATUS_TIMEOUT_VALUE;
    constexpr NtStatus StatusPending = STATUS_PENDING_VALUE;

    constexpr ULONG ObjectCaseInsensitive = OBJ_CASE_INSENSITIVE;
    constexpr ULONG FileOverwriteIf = FILE_OVERWRITE_IF;
    constexpr ULONG FileCreate = FILE_CREATE;
    constexpr ULONG FileSynchronousIoNonAlert = FILE_SYNCHRONOUS_IO_NONALERT;
    constexpr ULONG FileNonDirectoryFile = FILE_NON_DIRECTORY_FILE;
    constexpr ULONG FileDirectoryFile = FILE_DIRECTORY_FILE;
    constexpr ULONG RtlUserProcessParametersNormalized = 0x00000001UL;
    constexpr ULONG ThreadCreateFlagsCreateSuspended = 0x00000001UL;
    constexpr ULONG PsAttributeImageName = 0x00020005UL;

    // NTSTATUS 约定：非负值表示成功或信息状态，负值表示失败。
    inline bool IsSuccess(NtStatus Status)
    {
        return Status >= 0;
    }

    // NtReadFile/NtWriteFile/NtCreateFile 等 IO 接口返回异步/同步结果时使用。
    struct IoStatusBlock
    {
        union
        {
            NtStatus Status;
            void* Pointer;
        };
        ULONG_PTR Information;
    };

    struct ClientId
    {
        HANDLE UniqueProcess;
        HANDLE UniqueThread;
    };

    struct ObjectAttributes
    {
        ULONG Length;
        HANDLE RootDirectory;
        PUNICODE_STRING ObjectName;
        ULONG Attributes;
        void* SecurityDescriptor;
        void* SecurityQualityOfService;
    };

    // 下列 InformationClass 枚举对应 NtQuery/NtSet 系列接口的参数类型。
    // 只定义当前示例和 runtime 实际使用的枚举项，后续需要时继续按原始名称补充。
    enum class FILE_INFORMATION_CLASS : ULONG
    {
        FileStandardInformation = 5,
        FileRenameInformation = 10,
        FileDispositionInformation = 13,
    };

    enum class OBJECT_INFORMATION_CLASS : ULONG
    {
        ObjectNameInformation = 1,
    };

    enum class PROCESSINFOCLASS : ULONG
    {
        ProcessBasicInformation = 0,
    };

    enum class THREADINFOCLASS : ULONG
    {
        ThreadBasicInformation = 0,
    };

    enum class MEMORY_INFORMATION_CLASS : ULONG
    {
        MemoryBasicInformation = 0,
    };

    // NtCreateUserProcess 需要的创建状态结构。
    enum class PsCreateState : ULONG
    {
        InitialState = 0,
        FailOnFileOpen,
        FailOnSectionCreate,
        FailExeFormat,
        FailMachineMismatch,
        FailExeName,
        Success,
        MaximumStates,
    };

    struct PsCreateInfo
    {
        SIZE_T Size;
        PsCreateState State;
        union
        {
            struct
            {
                ULONG InitFlags;
                ACCESS_MASK AdditionalFileAccess;
            } InitState;

            struct
            {
                HANDLE FileHandle;
            } FailSection;

            struct
            {
                USHORT DllCharacteristics;
            } ExeFormat;

            struct
            {
                HANDLE IFEOKey;
            } ExeName;

            struct
            {
                ULONG OutputFlags;
                HANDLE FileHandle;
                HANDLE SectionHandle;
                ULONGLONG UserProcessParametersNative;
                ULONG UserProcessParametersWow64;
                ULONG CurrentParameterFlags;
                ULONGLONG PebAddressNative;
                ULONG PebAddressWow64;
                ULONGLONG ManifestAddress;
                ULONG ManifestSize;
            } SuccessState;
        } Data;
    };

    struct PsAttribute
    {
        ULONG_PTR Attribute;
        SIZE_T Size;
        void* ValuePtr;
        SIZE_T* ReturnLength;
    };

    struct PsAttributeList
    {
        SIZE_T TotalLength;
        PsAttribute Attributes[1];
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

    using NtQueryVirtualMemoryPtr = NtStatus(NTAPI*)(
        HANDLE ProcessHandle,
        const void* BaseAddress,
        MEMORY_INFORMATION_CLASS MemoryInformationClass,
        void* MemoryInformation,
        SIZE_T MemoryInformationLength,
        SIZE_T* ReturnLength);

    using NtAllocateVirtualMemoryPtr = NtStatus(NTAPI*)(
        HANDLE ProcessHandle,
        void** BaseAddress,
        ULONG_PTR ZeroBits,
        SIZE_T* RegionSize,
        ULONG AllocationType,
        ULONG Protect);

    using NtFreeVirtualMemoryPtr = NtStatus(NTAPI*)(
        HANDLE ProcessHandle,
        void** BaseAddress,
        SIZE_T* RegionSize,
        ULONG FreeType);

    using NtProtectVirtualMemoryPtr = NtStatus(NTAPI*)(
        HANDLE ProcessHandle,
        void** BaseAddress,
        SIZE_T* RegionSize,
        ULONG NewProtect,
        ULONG* OldProtect);

    using NtReadVirtualMemoryPtr = NtStatus(NTAPI*)(
        HANDLE ProcessHandle,
        void* BaseAddress,
        void* Buffer,
        SIZE_T Size,
        SIZE_T* BytesRead);

    using NtWriteVirtualMemoryPtr = NtStatus(NTAPI*)(
        HANDLE ProcessHandle,
        void* BaseAddress,
        const void* Buffer,
        SIZE_T Size,
        SIZE_T* BytesWritten);

    using NtQueryInformationProcessPtr = NtStatus(NTAPI*)(
        HANDLE ProcessHandle,
        PROCESSINFOCLASS ProcessInformationClass,
        void* ProcessInformation,
        ULONG ProcessInformationLength,
        ULONG* ReturnLength);

    using NtQueryInformationThreadPtr = NtStatus(NTAPI*)(
        HANDLE ThreadHandle,
        THREADINFOCLASS ThreadInformationClass,
        void* ThreadInformation,
        ULONG ThreadInformationLength,
        ULONG* ReturnLength);

    using NtOpenProcessPtr = NtStatus(NTAPI*)(
        HANDLE* ProcessHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        ClientId* ClientIdValue);

    using NtCreateThreadExPtr = NtStatus(NTAPI*)(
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

    using NtTerminateProcessPtr = NtStatus(NTAPI*)(
        HANDLE ProcessHandle,
        NtStatus ExitStatus);

    using NtSuspendThreadPtr = NtStatus(NTAPI*)(
        HANDLE ThreadHandle,
        ULONG* PreviousSuspendCount);

    using NtGetContextThreadPtr = NtStatus(NTAPI*)(
        HANDLE ThreadHandle,
        CONTEXT* ThreadContext);

    using NtSetContextThreadPtr = NtStatus(NTAPI*)(
        HANDLE ThreadHandle,
        CONTEXT* ThreadContext);

    using NtCreateUserProcessPtr = NtStatus(NTAPI*)(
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

    using NtQueryObjectPtr = NtStatus(NTAPI*)(
        HANDLE Handle,
        OBJECT_INFORMATION_CLASS ObjectInformationClass,
        void* ObjectInformation,
        ULONG ObjectInformationLength,
        ULONG* ReturnLength);

    using NtQueryKeyPtr = NtStatus(NTAPI*)(
        HANDLE KeyHandle,
        ULONG KeyInformationClass,
        void* KeyInformation,
        ULONG Length,
        ULONG* ResultLength);

    using NtDuplicateObjectPtr = NtStatus(NTAPI*)(
        HANDLE SourceProcessHandle,
        HANDLE SourceHandle,
        HANDLE TargetProcessHandle,
        HANDLE* TargetHandle,
        ACCESS_MASK DesiredAccess,
        ULONG HandleAttributes,
        ULONG Options);

    using ZwCreateFilePtr = NtStatus(NTAPI*)(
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

    using ZwOpenFilePtr = NtStatus(NTAPI*)(
        HANDLE* FileHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        IoStatusBlock* IoStatus,
        ULONG ShareAccess,
        ULONG OpenOptions);

    using NtWriteFilePtr = NtStatus(NTAPI*)(
        HANDLE FileHandle,
        HANDLE Event,
        IoApcRoutine ApcRoutine,
        void* ApcContext,
        IoStatusBlock* IoStatus,
        const void* Buffer,
        ULONG Length,
        LARGE_INTEGER* ByteOffset,
        ULONG* Key);

    using NtReadFilePtr = NtStatus(NTAPI*)(
        HANDLE FileHandle,
        HANDLE Event,
        IoApcRoutine ApcRoutine,
        void* ApcContext,
        IoStatusBlock* IoStatus,
        void* Buffer,
        ULONG Length,
        LARGE_INTEGER* ByteOffset,
        ULONG* Key);

    using NtQueryInformationFilePtr = NtStatus(NTAPI*)(
        HANDLE FileHandle,
        IoStatusBlock* IoStatus,
        void* FileInformation,
        ULONG Length,
        FILE_INFORMATION_CLASS FileInformationClass);

    using NtFsControlFilePtr = NtStatus(NTAPI*)(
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

    using NtSetInformationFilePtr = NtStatus(NTAPI*)(
        HANDLE FileHandle,
        IoStatusBlock* IoStatus,
        void* FileInformation,
        ULONG Length,
        FILE_INFORMATION_CLASS FileInformationClass);

    using NtDeleteFilePtr = NtStatus(NTAPI*)(
        ObjectAttributes* ObjectAttributesValue);

    using NtCreateSectionPtr = NtStatus(NTAPI*)(
        HANDLE* SectionHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        LARGE_INTEGER* MaximumSize,
        ULONG SectionPageProtection,
        ULONG AllocationAttributes,
        HANDLE FileHandle);

    using NtClosePtr = NtStatus(NTAPI*)(HANDLE Handle);

    using NtDelayExecutionPtr = NtStatus(NTAPI*)(
        BOOLEAN Alertable,
        LARGE_INTEGER* DelayInterval);

    using NtWaitForSingleObjectPtr = NtStatus(NTAPI*)(
        HANDLE Handle,
        BOOLEAN Alertable,
        LARGE_INTEGER* Timeout);

    using NtOpenThreadPtr = NtStatus(NTAPI*)(
        HANDLE* ThreadHandle,
        ACCESS_MASK DesiredAccess,
        ObjectAttributes* ObjectAttributesValue,
        ClientId* ClientIdValue);

    using NtResumeThreadPtr = NtStatus(NTAPI*)(
        HANDLE ThreadHandle,
        ULONG* SuspendCount);
}

#endif

