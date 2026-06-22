#include "MyNtExample.h"
#include "PrivateNtRuntime.h"

#include <cstdio>

// 控制台验证程序。
// 这里不封装业务逻辑，只按顺序调用 MyNtExample 中的示例函数并打印 OK/FAIL。
namespace
{
    const char* ResultText(bool Value)
    {
        return Value ? "OK" : "FAIL";
    }

    bool TestRoutineTable()
    {
        // 打印 runtime 生成的每个私有 stub 地址，方便确认 routine 表是否完整。
        bool AllPresent = true;
        for (std::uint32_t Index = 0; Index < static_cast<std::uint32_t>(NativeNt::RoutineId::Count); ++Index)
        {
            const auto Id = static_cast<NativeNt::RoutineId>(Index);
            void* Routine = NativeNt::Internal::GetRoutine(Id);
            const std::uint32_t RoutineHash = NativeNt::Internal::GetRoutineHash(Id);

            if (Routine == nullptr)
            {
                AllPresent = false;
            }

            std::printf("RoutineId %-2u hash 0x%08X %p\n", Index, RoutineHash, Routine);
        }

        return AllPresent;
    }
}


void test()
{
}


int main()
{

    test();

    getchar();
    //std::printf("NativeNtRuntimeClean Nt examples\n");

    const bool InitializeOk = NativeNt::Initialize();
   // std::printf("Initialize: %s\n", ResultText(InitializeOk));
    if (!InitializeOk)
    {
        return 1;
    }
    getchar();
    const bool RoutineTableOk = TestRoutineTable();
    //std::printf("Routine table: %s\n", ResultText(RoutineTableOk));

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
    NativeNt::Shutdown();
   // std::printf("Shutdown: OK\n");

    getchar();

    return RoutineTableOk &&
        WriteFileOk &&
        ReadFileOk &&
        MoveFileOk &&
        DeleteFileOk &&
        QueryFileInformationOk &&
        CopyFileOk &&
        CreateDeleteDirectoryOk &&
        VirtualMemoryOk &&
        QueryVirtualMemoryOk &&
        OpenProcessOk &&
        ReadProcessMemoryOk &&
        WriteProcessMemoryOk &&
        QueryProcessOk &&
        CreateUserProcessOk &&
        TerminateProcessOk &&
        OpenThreadOk &&
        QueryThreadInformationOk &&
        CreateThreadOk &&
        SuspendResumeThreadOk &&
        SuspendThreadOk &&
        GetContextThreadOk &&
        SetContextThreadOk &&
        DelayExecutionOk &&
        DuplicateHandleOk &&
        FsControlFileOk &&
        QueryObjectNameOk &&
        CreateSectionOk ? 0 : 2;
}
