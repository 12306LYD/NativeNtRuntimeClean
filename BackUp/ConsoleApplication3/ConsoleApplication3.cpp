
#include <iostream>

#include"../Source/Utily/Utily.h"

#include"../Source/Native/PrivateNtFuntion.h"
#include"../Source/Example/NtExample.h"

int main()
{
    std::cout << "Hello World!\n";

    //初始化
    bool ret = NativeNt::Initialize();
    if (!ret)
    {
        printf("NativeNt::Initialize failed\n");
        return 0;
    }

    const bool WriteFileOk = MyNtExample::WriteFileExample();
    // std::printf("ZwCreateFile/NtWriteFile/NtClose: %s\n", ResultText(WriteFileOk));

    const bool ReadFileOk = MyNtExample::ReadFileExample();
    // std::printf("ZwOpenFile/NtReadFile/NtClose: %s\n", ResultText(ReadFileOk));

    const bool MoveFileOk = MyNtExample::MoveFileExample();
    // std::printf("NtSetInformationFile rename: %s\n", ResultText(MoveFileOk));

    const bool DeleteFileOk = MyNtExample::DeleteFileExample();
    // std::printf("NtDeleteFile: %s\n", ResultText(DeleteFileOk));

    const bool QueryFileInformationOk = MyNtExample::QueryFileInformationExample();
    // std::printf("NtQueryInformationFile: %s\n", ResultText(QueryFileInformationOk));

    const bool CopyFileOk = MyNtExample::CopyFileExample();
    // std::printf("NtReadFile/NtWriteFile copy: %s\n", ResultText(CopyFileOk));

    const bool CreateDeleteDirectoryOk = MyNtExample::CreateDeleteDirectoryExample();
    // std::printf("ZwCreateFile directory/NtSetInformationFile delete: %s\n", ResultText(CreateDeleteDirectoryOk));

    const bool VirtualMemoryOk = MyNtExample::VirtualMemoryExample();
    // std::printf("NtAllocate/NtProtect/NtFree: %s\n", ResultText(VirtualMemoryOk));

    const bool QueryVirtualMemoryOk = MyNtExample::QueryVirtualMemoryExample();
    // std::printf("NtQueryVirtualMemory: %s\n", ResultText(QueryVirtualMemoryOk));

    const bool OpenProcessOk = MyNtExample::OpenProcessExample();
    //std::printf("NtOpenProcess: %s\n", ResultText(OpenProcessOk));

    const bool ReadProcessMemoryOk = MyNtExample::ReadProcessMemoryExample();
    //std::printf("NtReadVirtualMemory: %s\n", ResultText(ReadProcessMemoryOk));

    const bool WriteProcessMemoryOk = MyNtExample::WriteProcessMemoryExample();
    //std::printf("NtWriteVirtualMemory: %s\n", ResultText(WriteProcessMemoryOk));

    const bool QueryProcessOk = MyNtExample::QueryProcessExample();
    // std::printf("NtQueryInformationProcess: %s\n", ResultText(QueryProcessOk));

    const bool CreateUserProcessOk = MyNtExample::CreateUserProcessExample();
    //std::printf("NtCreateUserProcess: %s\n", ResultText(CreateUserProcessOk));

    const bool TerminateProcessOk = MyNtExample::TerminateProcessExample();
    // std::printf("NtTerminateProcess: %s\n", ResultText(TerminateProcessOk));

    const bool OpenThreadOk = MyNtExample::OpenThreadExample();
    //std::printf("NtOpenThread: %s\n", ResultText(OpenThreadOk));

    const bool QueryThreadInformationOk = MyNtExample::QueryThreadInformationExample();
    //std::printf("NtQueryInformationThread: %s\n", ResultText(QueryThreadInformationOk));

    const bool CreateThreadOk = MyNtExample::CreateThreadExample();
    //std::printf("NtCreateThreadEx/NtWaitForSingleObject: %s\n", ResultText(CreateThreadOk));

    const bool SuspendResumeThreadOk = MyNtExample::SuspendResumeThreadExample();
    //std::printf("NtCreateThreadEx suspended/NtResumeThread: %s\n", ResultText(SuspendResumeThreadOk));

    const bool SuspendThreadOk = MyNtExample::SuspendThreadExample();
    //std::printf("NtSuspendThread/NtResumeThread: %s\n", ResultText(SuspendThreadOk));

    const bool GetContextThreadOk = MyNtExample::GetContextThreadExample();
    // std::printf("NtGetContextThread: %s\n", ResultText(GetContextThreadOk));

    const bool SetContextThreadOk = MyNtExample::SetContextThreadExample();
    // std::printf("NtSetContextThread: %s\n", ResultText(SetContextThreadOk));

    const bool DelayExecutionOk = MyNtExample::DelayExecutionExample();
    //std::printf("NtDelayExecution: %s\n", ResultText(DelayExecutionOk));

    const bool DuplicateHandleOk = MyNtExample::DuplicateHandleExample();
    // std::printf("NtDuplicateObject: %s\n", ResultText(DuplicateHandleOk));

    const bool FsControlFileOk = MyNtExample::FsControlFileExample();
    // std::printf("NtFsControlFile: %s\n", ResultText(FsControlFileOk));

    const bool QueryObjectNameOk = MyNtExample::QueryObjectNameExample();
    // std::printf("NtQueryObject name: %s\n", ResultText(QueryObjectNameOk));

    const bool CreateSectionOk = MyNtExample::CreateSectionExample();
    // std::printf("NtCreateSection/NtClose: %s\n", ResultText(CreateSectionOk));

    MyNtExample::CleanupExampleFiles();


    //取消初始化
    NativeNt::Shutdown();

    return 0;
}


