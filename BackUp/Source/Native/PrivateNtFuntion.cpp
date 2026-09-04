
#include"PrivateNtFuntion.h"

#include"NtRuntimeInit.h"
#include"../Utily/Utily.h"

namespace
{
	// RoutineId 和函数指针类型必须匹配，否则参数调用约定会错误。
	template <typename FunctionType>
	FunctionType GetTypedRoutine(HashValue::RoutineId Id)
	{
		return reinterpret_cast<FunctionType>(NativeInit::GetRoutine(Id));
	}

	bool CanCallRuntime()
	{
		return NativeInit::IsRuntimeInitialized();
	}
}




bool NativeNt::Initialize()
{
	return NativeInit::InitializeRuntime();
}

void NativeNt::Shutdown()
{
	NativeInit::ShutdownRuntime();
}

bool NativeNt::IsInitialized()
{
	return NativeInit::IsRuntimeInitialized();
}

NativeNt::NtStatus NativeNt::NtQueryVirtualMemory(HANDLE ProcessHandle, const void* BaseAddress, MEMORY_INFORMATION_CLASS InformationClass, void* Information, SIZE_T InformationLength, SIZE_T* ReturnLength)
{
	const auto Function = GetTypedRoutine<NtQueryVirtualMemoryPtr>(HashValue::RoutineId::QueryVirtualMemory);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, BaseAddress, InformationClass, Information, InformationLength, ReturnLength)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtAllocateVirtualMemory(HANDLE ProcessHandle, void** BaseAddress, ULONG_PTR ZeroBits, SIZE_T* RegionSize, ULONG AllocationType, ULONG Protect)
{
	const auto Function = GetTypedRoutine<NtAllocateVirtualMemoryPtr>(HashValue::RoutineId::AllocateVirtualMemory);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, BaseAddress, ZeroBits, RegionSize, AllocationType, Protect)
		: StatusNotInitialized;
}

NativeNt::NtStatus NativeNt::NtFreeVirtualMemory(HANDLE ProcessHandle, void** BaseAddress, SIZE_T* RegionSize, ULONG FreeType)
{
	const auto Function = GetTypedRoutine<NtFreeVirtualMemoryPtr>(HashValue::RoutineId::FreeVirtualMemory);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, BaseAddress, RegionSize, FreeType)
		: StatusNotInitialized;
}

NativeNt::NtStatus NativeNt::NtProtectVirtualMemory(HANDLE ProcessHandle, void** BaseAddress, SIZE_T* RegionSize, ULONG NewProtect, ULONG* OldProtect)
{
	const auto Function = GetTypedRoutine<NtProtectVirtualMemoryPtr>(HashValue::RoutineId::ProtectVirtualMemory);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, BaseAddress, RegionSize, NewProtect, OldProtect)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtReadVirtualMemory(HANDLE ProcessHandle, void* BaseAddress, void* Buffer, SIZE_T Size, SIZE_T* BytesRead)
{
	const auto Function = GetTypedRoutine<NtReadVirtualMemoryPtr>(HashValue::RoutineId::ReadVirtualMemory);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, BaseAddress, Buffer, Size, BytesRead)
		: StatusNotInitialized;

	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtWriteVirtualMemory(HANDLE ProcessHandle, void* BaseAddress, const void* Buffer, SIZE_T Size, SIZE_T* BytesWritten)
{
	const auto Function = GetTypedRoutine<NtWriteVirtualMemoryPtr>(HashValue::RoutineId::WriteVirtualMemory);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, BaseAddress, Buffer, Size, BytesWritten)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtQueryInformationProcess(HANDLE ProcessHandle, PROCESSINFOCLASS InformationClass, void* Information, ULONG InformationLength, ULONG* ReturnLength)
{
	const auto Function = GetTypedRoutine<NtQueryInformationProcessPtr>(HashValue::RoutineId::QueryInformationProcess);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, InformationClass, Information, InformationLength, ReturnLength)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtQueryInformationThread(HANDLE ThreadHandle, THREADINFOCLASS InformationClass, void* Information, ULONG InformationLength, ULONG* ReturnLength)
{
	const auto Function = GetTypedRoutine<NtQueryInformationThreadPtr>(HashValue::RoutineId::QueryInformationThread);
	return CanCallRuntime() && Function
		? Function(ThreadHandle, InformationClass, Information, InformationLength, ReturnLength)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtOpenProcess(HANDLE* ProcessHandle, ACCESS_MASK DesiredAccess, ObjectAttributes* ObjectAttributesValue, ClientId* ClientIdValue)
{
	const auto Function = GetTypedRoutine<NtOpenProcessPtr>(HashValue::RoutineId::OpenProcess);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, DesiredAccess, ObjectAttributesValue, ClientIdValue)
		: StatusNotInitialized;

	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtCreateThreadEx(HANDLE* ThreadHandle, ACCESS_MASK DesiredAccess, ObjectAttributes* ObjectAttributesValue, HANDLE ProcessHandle, void* StartRoutine, void* Argument, ULONG CreateFlags, SIZE_T ZeroBits, SIZE_T StackSize, SIZE_T MaximumStackSize, void* AttributeList)
{
	const auto Function = GetTypedRoutine<NtCreateThreadExPtr>(HashValue::RoutineId::CreateThreadEx);
	return CanCallRuntime() && Function
		? Function(ThreadHandle, DesiredAccess, ObjectAttributesValue, ProcessHandle, StartRoutine, Argument, CreateFlags, ZeroBits, StackSize, MaximumStackSize, AttributeList)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtTerminateProcess(HANDLE ProcessHandle, NtStatus ExitStatus)
{
	const auto Function = GetTypedRoutine<NtTerminateProcessPtr>(HashValue::RoutineId::TerminateProcess);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, ExitStatus)
		: StatusNotInitialized;

	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtSuspendThread(HANDLE ThreadHandle, ULONG* PreviousSuspendCount)
{
	const auto Function = GetTypedRoutine<NtSuspendThreadPtr>(HashValue::RoutineId::SuspendThread);
	return CanCallRuntime() && Function
		? Function(ThreadHandle, PreviousSuspendCount)
		: StatusNotInitialized;

	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtGetContextThread(HANDLE ThreadHandle, CONTEXT* ThreadContext)
{
	const auto Function = GetTypedRoutine<NtGetContextThreadPtr>(HashValue::RoutineId::GetContextThread);
	return CanCallRuntime() && Function
		? Function(ThreadHandle, ThreadContext)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtSetContextThread(HANDLE ThreadHandle, CONTEXT* ThreadContext)
{
	const auto Function = GetTypedRoutine<NtSetContextThreadPtr>(HashValue::RoutineId::SetContextThread);
	return CanCallRuntime() && Function
		? Function(ThreadHandle, ThreadContext)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtCreateUserProcess(HANDLE* ProcessHandle, HANDLE* ThreadHandle, ACCESS_MASK ProcessDesiredAccess, ACCESS_MASK ThreadDesiredAccess, ObjectAttributes* ProcessObjectAttributes, ObjectAttributes* ThreadObjectAttributes, ULONG ProcessFlags, ULONG ThreadFlags, PRTL_USER_PROCESS_PARAMETERS ProcessParameters, PsCreateInfo* CreateInfo, PsAttributeList* AttributeList)
{
	const auto Function = GetTypedRoutine<NtCreateUserProcessPtr>(HashValue::RoutineId::CreateUserProcess);
	return CanCallRuntime() && Function
		? Function(ProcessHandle, ThreadHandle, ProcessDesiredAccess, ThreadDesiredAccess, ProcessObjectAttributes, ThreadObjectAttributes, ProcessFlags, ThreadFlags, ProcessParameters, CreateInfo, AttributeList)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtQueryObject(HANDLE Handle, OBJECT_INFORMATION_CLASS InformationClass, void* Information, ULONG InformationLength, ULONG* ReturnLength)
{
	const auto Function = GetTypedRoutine<NtQueryObjectPtr>(HashValue::RoutineId::QueryObject);
	return CanCallRuntime() && Function
		? Function(Handle, InformationClass, Information, InformationLength, ReturnLength)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtQueryKey(HANDLE KeyHandle, ULONG InformationClass, void* Information, ULONG InformationLength, ULONG* ReturnLength)
{
	const auto Function = GetTypedRoutine<NtQueryKeyPtr>(HashValue::RoutineId::QueryKey);
	return CanCallRuntime() && Function
		? Function(KeyHandle, InformationClass, Information, InformationLength, ReturnLength)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtDuplicateObject(HANDLE SourceProcessHandle, HANDLE SourceHandle, HANDLE TargetProcessHandle, HANDLE* TargetHandle, ACCESS_MASK DesiredAccess, ULONG HandleAttributes, ULONG Options)
{
	const auto Function = GetTypedRoutine<NtDuplicateObjectPtr>(HashValue::RoutineId::DuplicateObject);
	return CanCallRuntime() && Function
		? Function(SourceProcessHandle, SourceHandle, TargetProcessHandle, TargetHandle, DesiredAccess, HandleAttributes, Options)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::ZwCreateFile(HANDLE* FileHandle, ACCESS_MASK DesiredAccess, ObjectAttributes* ObjectAttributesValue, IoStatusBlock* IoStatus, LARGE_INTEGER* AllocationSize, ULONG FileAttributes, ULONG ShareAccess, ULONG CreateDisposition, ULONG CreateOptions, void* EaBuffer, ULONG EaLength)
{
	const auto Function = GetTypedRoutine<ZwCreateFilePtr>(HashValue::RoutineId::ZwCreateFile);
	return CanCallRuntime() && Function
		? Function(FileHandle, DesiredAccess, ObjectAttributesValue, IoStatus, AllocationSize, FileAttributes, ShareAccess, CreateDisposition, CreateOptions, EaBuffer, EaLength)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::ZwOpenFile(HANDLE* FileHandle, ACCESS_MASK DesiredAccess, ObjectAttributes* ObjectAttributesValue, IoStatusBlock* IoStatus, ULONG ShareAccess, ULONG OpenOptions)
{
	const auto Function = GetTypedRoutine<ZwOpenFilePtr>(HashValue::RoutineId::ZwOpenFile);
	return CanCallRuntime() && Function
		? Function(FileHandle, DesiredAccess, ObjectAttributesValue, IoStatus, ShareAccess, OpenOptions)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtWriteFile(HANDLE FileHandle, HANDLE Event, IoApcRoutine ApcRoutine, void* ApcContext, IoStatusBlock* IoStatus, const void* Buffer, ULONG Length, LARGE_INTEGER* ByteOffset, ULONG* Key)
{
	const auto Function = GetTypedRoutine<NtWriteFilePtr>(HashValue::RoutineId::WriteFile);
	return CanCallRuntime() && Function
		? Function(FileHandle, Event, ApcRoutine, ApcContext, IoStatus, Buffer, Length, ByteOffset, Key)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtReadFile(HANDLE FileHandle, HANDLE Event, IoApcRoutine ApcRoutine, void* ApcContext, IoStatusBlock* IoStatus, void* Buffer, ULONG Length, LARGE_INTEGER* ByteOffset, ULONG* Key)
{
	const auto Function = GetTypedRoutine<NtReadFilePtr>(HashValue::RoutineId::ReadFile);
	return CanCallRuntime() && Function
		? Function(FileHandle, Event, ApcRoutine, ApcContext, IoStatus, Buffer, Length, ByteOffset, Key)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtQueryInformationFile(HANDLE FileHandle, IoStatusBlock* IoStatus, void* FileInformation, ULONG Length, FILE_INFORMATION_CLASS FileInformationClass)
{
	const auto Function = GetTypedRoutine<NtQueryInformationFilePtr>(HashValue::RoutineId::QueryInformationFile);
	return CanCallRuntime() && Function
		? Function(FileHandle, IoStatus, FileInformation, Length, FileInformationClass)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtFsControlFile(HANDLE FileHandle, HANDLE Event, IoApcRoutine ApcRoutine, void* ApcContext, IoStatusBlock* IoStatus, ULONG FsControlCode, const void* InputBuffer, ULONG InputBufferLength, void* OutputBuffer, ULONG OutputBufferLength)
{
	const auto Function = GetTypedRoutine<NtFsControlFilePtr>(HashValue::RoutineId::FsControlFile);
	return CanCallRuntime() && Function
		? Function(FileHandle, Event, ApcRoutine, ApcContext, IoStatus, FsControlCode, InputBuffer, InputBufferLength, OutputBuffer, OutputBufferLength)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtSetInformationFile(HANDLE FileHandle, IoStatusBlock* IoStatus, void* FileInformation, ULONG Length, FILE_INFORMATION_CLASS FileInformationClass)
{
	const auto Function = GetTypedRoutine<NtSetInformationFilePtr>(HashValue::RoutineId::SetInformationFile);
	return CanCallRuntime() && Function
		? Function(FileHandle, IoStatus, FileInformation, Length, FileInformationClass)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtDeleteFile(ObjectAttributes* ObjectAttributesValue)
{
	const auto Function = GetTypedRoutine<NtDeleteFilePtr>(HashValue::RoutineId::DeleteFileRoutine);
	return CanCallRuntime() && Function
		? Function(ObjectAttributesValue)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtCreateSection(HANDLE* SectionHandle, ACCESS_MASK DesiredAccess, ObjectAttributes* ObjectAttributesValue, LARGE_INTEGER* MaximumSize, ULONG SectionPageProtection, ULONG AllocationAttributes, HANDLE FileHandle)
{
	const auto Function = GetTypedRoutine<NtCreateSectionPtr>(HashValue::RoutineId::CreateSection);
	return CanCallRuntime() && Function
		? Function(SectionHandle, DesiredAccess, ObjectAttributesValue, MaximumSize, SectionPageProtection, AllocationAttributes, FileHandle)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtClose(HANDLE Handle)
{
	const auto Function = GetTypedRoutine<NtClosePtr>(HashValue::RoutineId::Close);
	return CanCallRuntime() && Function
		? Function(Handle)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtDelayExecution(BOOLEAN Alertable, LARGE_INTEGER* DelayInterval)
{
	const auto Function = GetTypedRoutine<NtDelayExecutionPtr>(HashValue::RoutineId::DelayExecution);
	return CanCallRuntime() && Function
		? Function(Alertable, DelayInterval)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtWaitForSingleObject(HANDLE Handle, BOOLEAN Alertable, LARGE_INTEGER* Timeout)
{
	const auto Function = GetTypedRoutine<NtWaitForSingleObjectPtr>(HashValue::RoutineId::WaitForSingleObject);
	return CanCallRuntime() && Function
		? Function(Handle, Alertable, Timeout)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtOpenThread(HANDLE* ThreadHandle, ACCESS_MASK DesiredAccess, ObjectAttributes* ObjectAttributesValue, ClientId* ClientIdValue)
{
	const auto Function = GetTypedRoutine<NtOpenThreadPtr>(HashValue::RoutineId::OpenThread);
	return CanCallRuntime() && Function
		? Function(ThreadHandle, DesiredAccess, ObjectAttributesValue, ClientIdValue)
		: StatusNotInitialized;
	return NtStatus();
}

NativeNt::NtStatus NativeNt::NtResumeThread(HANDLE ThreadHandle, ULONG* SuspendCount)
{
	const auto Function = GetTypedRoutine<NtResumeThreadPtr>(HashValue::RoutineId::ResumeThread);
	return CanCallRuntime() && Function
		? Function(ThreadHandle, SuspendCount)
		: StatusNotInitialized;
	return NtStatus();
}
