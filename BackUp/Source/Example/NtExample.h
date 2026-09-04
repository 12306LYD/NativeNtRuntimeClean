#ifndef NATIVE_NT_RUNTIME_CLEAN_MY_NT_EXAMPLE_H
#define NATIVE_NT_RUNTIME_CLEAN_MY_NT_EXAMPLE_H




#include"../Native/PrivateNtFuntion.h"

namespace MyNtExample
{
    // 演示使用 ZwCreateFile 创建/覆盖文件，然后用 NtWriteFile 写入数据。
    bool WriteFileExample();

    // 演示使用 ZwOpenFile 打开文件，然后用 NtReadFile 读取数据。
    bool ReadFileExample();

    // 演示使用 NtSetInformationFile(FileRenameInformation) 重命名/移动文件。
    bool MoveFileExample();

    // 演示使用 NtDeleteFile 删除文件。
    bool DeleteFileExample();

    // 演示使用 NtQueryInformationFile 查询文件大小等基础信息。
    bool QueryFileInformationExample();

    // 演示使用 NtReadFile 和 NtWriteFile 完成文件复制流程。
    bool CopyFileExample();

    // 演示使用 ZwCreateFile 创建目录，并用 NtSetInformationFile 删除空目录。
    bool CreateDeleteDirectoryExample();

    // 演示使用 NtAllocateVirtualMemory/NtProtectVirtualMemory/NtFreeVirtualMemory 管理虚拟内存。
    bool VirtualMemoryExample();

    // 演示使用 NtQueryVirtualMemory 查询虚拟内存区域信息。
    bool QueryVirtualMemoryExample();

    // 演示使用 NtOpenProcess 打开当前进程句柄。
    bool OpenProcessExample();

    // 演示使用 NtReadVirtualMemory 读取当前进程内存。
    bool ReadProcessMemoryExample();

    // 演示使用 NtWriteVirtualMemory 写入当前进程内存。
    bool WriteProcessMemoryExample();

    // 演示使用 NtQueryInformationProcess 查询当前进程基础信息。
    bool QueryProcessExample();

    // 演示使用 NtCreateUserProcess 创建一个正常退出的 cmd.exe 子进程。
    bool CreateUserProcessExample();

    // 演示使用 NtCreateUserProcess 创建挂起子进程，然后用 NtTerminateProcess 结束它。
    bool TerminateProcessExample();

    // 演示使用 NtOpenThread 打开当前线程句柄。
    bool OpenThreadExample();

    // 演示使用 NtQueryInformationThread 查询当前线程基础信息。
    bool QueryThreadInformationExample();

    // 演示使用 NtCreateThreadEx 创建线程，并用 NtWaitForSingleObject 等待线程结束。
    bool CreateThreadExample();

    // 演示使用 NtCreateThreadEx 创建挂起线程，然后用 NtResumeThread 恢复执行。
    bool SuspendResumeThreadExample();

    // 演示使用 NtSuspendThread 挂起正在运行的线程，然后用 NtResumeThread 恢复。
    bool SuspendThreadExample();

    // 演示使用 NtGetContextThread 读取挂起线程的 CONTEXT。
    bool GetContextThreadExample();

    // 演示使用 NtSetContextThread 将读取到的 CONTEXT 原样写回挂起线程。
    bool SetContextThreadExample();

    // 演示使用 NtDelayExecution 实现纯 Nt 延迟等待。
    bool DelayExecutionExample();

    // 演示使用 NtDuplicateObject 复制句柄。
    bool DuplicateHandleExample();

    // 演示使用 NtFsControlFile 向文件系统发送控制码。
    bool FsControlFileExample();

    // 演示使用 NtQueryObject 查询对象名称。
    bool QueryObjectNameExample();

    // 演示使用 NtCreateSection 创建匿名 section 对象。
    bool CreateSectionExample();

    // 清理所有示例可能创建的测试文件和目录。
    void CleanupExampleFiles();
}

#endif

