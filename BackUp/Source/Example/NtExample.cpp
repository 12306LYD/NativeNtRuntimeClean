
#include"NtExample.h"


#include <cstddef>
#include <cstdint>
#include <winioctl.h>

#include"../Utily/Utily.h"
#include"../Utily/PeParser.h"

// MyNtExample.cpp 是“如何直接使用 NativeNt::NtXxx/ZwXxx”的示例集合。
// 这里刻意不再封装一层 Win32 风格 API，而是在每个 Example 函数中直接构造参数并调用 Nt 接口。
namespace MyNtExample
{
    namespace
    {
        // 示例创建的临时文件/目录名，CleanupExampleFiles 会统一兜底清理。
        const wchar_t WriteFileName[] = L"my_nt_example_write.txt";
        const wchar_t MoveSourceFileName[] = L"my_nt_example_move_source.txt";
        const wchar_t MoveTargetFileName[] = L"my_nt_example_move_target.txt";
        const wchar_t DeleteFileName[] = L"my_nt_example_delete.txt";
        const wchar_t QueryFileName[] = L"my_nt_example_query.txt";
        const wchar_t CopySourceFileName[] = L"my_nt_example_copy_source.txt";
        const wchar_t CopyTargetFileName[] = L"my_nt_example_copy_target.txt";
        const wchar_t FsControlFileName[] = L"my_nt_example_fs_control.txt";
        const wchar_t ObjectNameFileName[] = L"my_nt_example_object_name.txt";
        const wchar_t DirectoryName[] = L"my_nt_example_directory";

        // 线程示例使用的状态值，避免测试逻辑里散落魔法数字。
        constexpr LONG ThreadExampleCompletedValue = 0x4E545452;

        enum ControlledThreadState : LONG
        {
            ControlledThreadInitial = 0,
            ControlledThreadRunning = 1,
            ControlledThreadStopRequested = 2,
            ControlledThreadStopped = 3,
        };

        volatile LONG ThreadExampleValue = 0;
        volatile LONG ControlledThreadExampleState = ControlledThreadInitial;

        using RtlCreateProcessParametersExPtr = NativeNt::NtStatus(NTAPI*)(
            PRTL_USER_PROCESS_PARAMETERS* ProcessParameters,
            PUNICODE_STRING ImagePathName,
            PUNICODE_STRING DllPath,
            PUNICODE_STRING CurrentDirectory,
            PUNICODE_STRING CommandLine,
            void* Environment,
            PUNICODE_STRING WindowTitle,
            PUNICODE_STRING DesktopInfo,
            PUNICODE_STRING ShellInfo,
            PUNICODE_STRING RuntimeData,
            ULONG Flags);

        // NtCreateUserProcess 需要 RTL_USER_PROCESS_PARAMETERS。
        // 这里解析 ntdll 的 RtlCreateProcessParametersEx/RtlDestroyProcessParameters 来构造和释放该结构。
        using RtlDestroyProcessParametersPtr = NativeNt::NtStatus(NTAPI*)(
            PRTL_USER_PROCESS_PARAMETERS ProcessParameters);

        // 下列结构是 NtQuery/NtSet 示例实际使用的信息结构，只保留当前示例需要的字段。
        struct FileStandardInformation
        {
            LARGE_INTEGER AllocationSize;
            LARGE_INTEGER EndOfFile;
            ULONG NumberOfLinks;
            BOOLEAN DeletePending;
            BOOLEAN Directory;
        };

        struct FileRenameInformation
        {
            BOOLEAN ReplaceIfExists;
            HANDLE RootDirectory;
            ULONG FileNameLength;
            wchar_t FileName[1];
        };

        struct FileDispositionInformation
        {
            BOOLEAN DeleteFile;
        };

        struct NativeThreadBasicInformation
        {
            NativeNt::NtStatus ExitStatus;
            void* TebAddress;
            NativeNt::ClientId ClientId;
            ULONG_PTR AffinityMask;
            LONG Priority;
            LONG BasePriority;
        };

        struct ObjectNameInformation
        {
            UNICODE_STRING Name;
            wchar_t NameBuffer[1];
        };

        DWORD WINAPI ThreadExampleRoutine(void* Parameter)
        {
            auto* Value = static_cast<volatile LONG*>(Parameter);
            if (Value != nullptr)
            {
                InterlockedExchange(const_cast<LONG*>(Value), ThreadExampleCompletedValue);
            }

            return 0;
        }

        void DelayMillisecondsByNt(LONG Milliseconds)
        {
            LARGE_INTEGER DelayInterval = {};
            DelayInterval.QuadPart = -static_cast<LONGLONG>(Milliseconds) * 1000LL * 10LL;
            NativeNt::NtDelayExecution(FALSE, &DelayInterval);
        }

        DWORD WINAPI ControlledThreadRoutine(void* Parameter)
        {
            auto* State = static_cast<volatile LONG*>(Parameter);
            if (State == nullptr)
            {
                return 1;
            }

            InterlockedExchange(const_cast<LONG*>(State), ControlledThreadRunning);
            while (*State != ControlledThreadStopRequested)
            {
                DelayMillisecondsByNt(1);
            }

            InterlockedExchange(const_cast<LONG*>(State), ControlledThreadStopped);
            return 0;
        }

        bool WaitForThreadState(volatile LONG* State, LONG ExpectedValue, ULONG TimeoutMilliseconds)
        {
            for (ULONG Index = 0; Index < TimeoutMilliseconds; ++Index)
            {
                if (*State == ExpectedValue)
                {
                    return true;
                }

                DelayMillisecondsByNt(1);
            }

            return *State == ExpectedValue;
        }

        bool AppendWideText(
            wchar_t* Buffer,
            std::uint32_t BufferCount,
            std::uint32_t* Length,
            const wchar_t* Text)
        {
            if (Buffer == nullptr || Length == nullptr || Text == nullptr)
            {
                return false;
            }

            std::uint32_t CurrentLength = *Length;
            while (*Text != L'\0')
            {
                if (CurrentLength + 1 >= BufferCount)
                {
                    return false;
                }

                Buffer[CurrentLength++] = *Text++;
            }

            Buffer[CurrentLength] = L'\0';
            *Length = CurrentLength;
            return true;
        }

        // PEB 当前目录可能已经带尾部反斜杠，路径拼接时只在需要时追加。
        bool AppendPathSeparatorIfNeeded(
            wchar_t* Buffer,
            std::uint32_t BufferCount,
            std::uint32_t* Length)
        {
            if (Buffer == nullptr || Length == nullptr)
            {
                return false;
            }

            if (*Length == 0)
            {
                return false;
            }

            const wchar_t LastCharacter = Buffer[*Length - 1];
            return LastCharacter == L'\\' || LastCharacter == L'/'
                ? true
                : AppendWideText(Buffer, BufferCount, Length, L"\\");
        }


        bool CopyPebUnicodeString(
            wchar_t* Buffer,
            std::uint32_t BufferCount,
            const Parser::PebUnicodeString& Source)
        {
            return Utily::CopyWideText(
                Buffer,
                BufferCount,
                Source.Buffer,
                Source.Length / sizeof(wchar_t));
        }

        bool GetCurrentDirectoryPath(wchar_t* Buffer, std::uint32_t BufferCount)
        {
            auto* ProcessPeb = static_cast<Parser::Peb*>(Parser::GetCurrentPeb());
            if (ProcessPeb == nullptr || ProcessPeb->ProcessParameters == nullptr)
            {
                return false;
            }

            return CopyPebUnicodeString(
                Buffer,
                BufferCount,
                ProcessPeb->ProcessParameters->CurrentDirectory.DosPath);
        }


        bool BuildCurrentDirectoryNtPath(
            const wchar_t* FileName,
            wchar_t* NtPathBuffer,
            std::uint32_t NtPathBufferCount)
        {
            // 从 PEB ProcessParameters 取当前目录，拼成 Nt 路径：\??\C:\path\file。
            if (FileName == nullptr || NtPathBuffer == nullptr || NtPathBufferCount == 0)
            {
                return false;
            }

            wchar_t DosPath[MAX_PATH + 64] = {};
            if (!GetCurrentDirectoryPath(
                DosPath,
                static_cast<std::uint32_t>(sizeof(DosPath) / sizeof(DosPath[0]))))
            {
                return false;
            }

            std::uint32_t DosLength = static_cast<std::uint32_t>(Utily::WideStringLength(DosPath));
            if (!AppendPathSeparatorIfNeeded(DosPath, static_cast<std::uint32_t>(sizeof(DosPath) / sizeof(DosPath[0])), &DosLength) ||
                !AppendWideText(DosPath, static_cast<std::uint32_t>(sizeof(DosPath) / sizeof(DosPath[0])), &DosLength, FileName))
            {
                return false;
            }

            std::uint32_t NtLength = 0;
            return AppendWideText(NtPathBuffer, NtPathBufferCount, &NtLength, L"\\??\\") &&
                AppendWideText(NtPathBuffer, NtPathBufferCount, &NtLength, DosPath);
        }

        bool GetWideTextByteLength(
            const wchar_t* Text,
            ULONG* ByteLength)
        {
            if (Text == nullptr || ByteLength == nullptr)
            {
                return false;
            }

            ULONG Length = 0;
            while (*Text != L'\0')
            {
                Length += sizeof(wchar_t);
                ++Text;
            }

            *ByteLength = Length;
            return true;
        }

        void CopyWideTextBytes(
            wchar_t* Target,
            const wchar_t* Source,
            ULONG ByteLength)
        {
            const ULONG CharacterCount = ByteLength / sizeof(wchar_t);
            for (ULONG Index = 0; Index < CharacterCount; ++Index)
            {
                Target[Index] = Source[Index];
            }
        }

        void InitUnicodeStringFromNtPath(
            UNICODE_STRING* Target,
            const wchar_t* NtPath)
        {
            Target->Buffer = const_cast<wchar_t*>(NtPath);
            Target->Length = 0;
            while (NtPath[Target->Length / sizeof(wchar_t)] != L'\0')
            {
                Target->Length = static_cast<USHORT>(Target->Length + sizeof(wchar_t));
            }
            Target->MaximumLength = static_cast<USHORT>(Target->Length + sizeof(wchar_t));
        }

        bool BuildSystemFilePath(
            const wchar_t* FileName,
            wchar_t* DosPathBuffer,
            std::uint32_t DosPathBufferCount,
            wchar_t* NtPathBuffer,
            std::uint32_t NtPathBufferCount)
        {
            // 从 PEB Ldr 中 ntdll.dll 的完整路径推导 System32 目录，再拼出目标系统程序路径。
            if (FileName == nullptr ||
                DosPathBuffer == nullptr ||
                DosPathBufferCount == 0 ||
                NtPathBuffer == nullptr ||
                NtPathBufferCount == 0)
            {
                return false;
            }

            std::uint32_t DosLength = 0;
            if (!AppendWideText(DosPathBuffer, DosPathBufferCount, &DosLength, L"C:\\Windows\\System32"))
            {
                return false;
            }

            if (!AppendPathSeparatorIfNeeded(DosPathBuffer, DosPathBufferCount, &DosLength) ||
                !AppendWideText(DosPathBuffer, DosPathBufferCount, &DosLength, FileName))
            {
                return false;
            }

            std::uint32_t NtLength = 0;
            return AppendWideText(NtPathBuffer, NtPathBufferCount, &NtLength, L"\\??\\") &&
                AppendWideText(NtPathBuffer, NtPathBufferCount, &NtLength, DosPathBuffer);
        }

        bool BuildQuotedCommandLine(
            const wchar_t* ImageDosPath,
            const wchar_t* Arguments,
            wchar_t* CommandLineBuffer,
            std::uint32_t CommandLineBufferCount)
        {
            if (ImageDosPath == nullptr ||
                Arguments == nullptr ||
                CommandLineBuffer == nullptr ||
                CommandLineBufferCount == 0)
            {
                return false;
            }

            std::uint32_t Length = 0;
            return AppendWideText(CommandLineBuffer, CommandLineBufferCount, &Length, L"\"") &&
                AppendWideText(CommandLineBuffer, CommandLineBufferCount, &Length, ImageDosPath) &&
                AppendWideText(CommandLineBuffer, CommandLineBufferCount, &Length, L"\" ") &&
                AppendWideText(CommandLineBuffer, CommandLineBufferCount, &Length, Arguments);
        }

        bool GetRtlProcessParameterRoutines(
            RtlCreateProcessParametersExPtr* CreateRoutine,
            RtlDestroyProcessParametersPtr* DestroyRoutine)
        {
            if (CreateRoutine == nullptr || DestroyRoutine == nullptr)
            {
                return false;
            }

            void* NtdllBase = Parser::GetLoadedModuleBase(HashValue::Module::Ntdll);
            if (NtdllBase == nullptr)
            {
                return false;
            }

            *CreateRoutine = reinterpret_cast<RtlCreateProcessParametersExPtr>(
                Parser::GetExportRoutineAddressByHash(
                    NtdllBase,
                    HashValue::Routine::RtlCreateProcessParametersEx));
            *DestroyRoutine = reinterpret_cast<RtlDestroyProcessParametersPtr>(
                Parser::GetExportRoutineAddressByHash(
                    NtdllBase,
                    HashValue::Routine::RtlDestroyProcessParameters));

            return *CreateRoutine != nullptr && *DestroyRoutine != nullptr;
        }
    }

    // 示例：直接使用 ZwCreateFile 创建/覆盖文件，使用 NtWriteFile 写入文本，最后 NtClose 关闭句柄。
    bool WriteFileExample()
    {
        wchar_t NtPath[MAX_PATH + 64] = {};
        if (!BuildCurrentDirectoryNtPath(WriteFileName, NtPath, static_cast<std::uint32_t>(sizeof(NtPath) / sizeof(NtPath[0]))))
        {
            return false;
        }

        UNICODE_STRING FileName = {};
        InitUnicodeStringFromNtPath(&FileName, NtPath);

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);
        Attributes.RootDirectory = nullptr;
        Attributes.ObjectName = &FileName;
        Attributes.Attributes = NativeNt::ObjectCaseInsensitive;
        Attributes.SecurityDescriptor = nullptr;
        Attributes.SecurityQualityOfService = nullptr;

        HANDLE FileHandle = nullptr;
        NativeNt::IoStatusBlock CreateStatusBlock = {};
        NativeNt::NtStatus Status = NativeNt::ZwCreateFile(
            &FileHandle,
            GENERIC_WRITE | SYNCHRONIZE,
            &Attributes,
            &CreateStatusBlock,
            nullptr,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileOverwriteIf,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile,
            nullptr,
            0);
        if (!NativeNt::IsSuccess(Status) || FileHandle == nullptr)
        {
            return false;
        }

        const char Message[] = "MyNtExample: ZwCreateFile + NtWriteFile + NtClose\r\n";
        NativeNt::IoStatusBlock WriteStatusBlock = {};
        Status = NativeNt::NtWriteFile(
            FileHandle,
            nullptr,
            nullptr,
            nullptr,
            &WriteStatusBlock,
            Message,
            static_cast<ULONG>(sizeof(Message) - 1),
            nullptr,
            nullptr);

        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(FileHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(CloseStatus) &&
            WriteStatusBlock.Information == sizeof(Message) - 1;
    }

    // 示例：直接使用 ZwOpenFile 打开已有文件，使用 NtReadFile 读取内容，最后 NtClose 关闭句柄。
    bool ReadFileExample()
    {
        wchar_t NtPath[MAX_PATH + 64] = {};
        if (!BuildCurrentDirectoryNtPath(WriteFileName, NtPath, static_cast<std::uint32_t>(sizeof(NtPath) / sizeof(NtPath[0]))))
        {
            return false;
        }

        UNICODE_STRING FileName = {};
        InitUnicodeStringFromNtPath(&FileName, NtPath);

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);
        Attributes.RootDirectory = nullptr;
        Attributes.ObjectName = &FileName;
        Attributes.Attributes = NativeNt::ObjectCaseInsensitive;
        Attributes.SecurityDescriptor = nullptr;
        Attributes.SecurityQualityOfService = nullptr;

        HANDLE FileHandle = nullptr;
        NativeNt::IoStatusBlock OpenStatusBlock = {};
        NativeNt::NtStatus Status = NativeNt::ZwOpenFile(
            &FileHandle,
            GENERIC_READ | SYNCHRONIZE,
            &Attributes,
            &OpenStatusBlock,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile);
        if (!NativeNt::IsSuccess(Status) || FileHandle == nullptr)
        {
            return false;
        }

        char Buffer[128] = {};
        NativeNt::IoStatusBlock ReadStatusBlock = {};
        Status = NativeNt::NtReadFile(
            FileHandle,
            nullptr,
            nullptr,
            nullptr,
            &ReadStatusBlock,
            Buffer,
            sizeof(Buffer),
            nullptr,
            nullptr);

        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(FileHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(CloseStatus) &&
            ReadStatusBlock.Information > 0 &&
            Buffer[0] == 'M';
    }

    // 示例：直接构造 FILE_RENAME_INFORMATION，并通过 NtSetInformationFile 完成文件重命名。
    bool MoveFileExample()
    {
        wchar_t SourceNtPath[MAX_PATH + 64] = {};
        wchar_t TargetNtPath[MAX_PATH + 64] = {};
        if (!BuildCurrentDirectoryNtPath(MoveSourceFileName, SourceNtPath, static_cast<std::uint32_t>(sizeof(SourceNtPath) / sizeof(SourceNtPath[0]))) ||
            !BuildCurrentDirectoryNtPath(MoveTargetFileName, TargetNtPath, static_cast<std::uint32_t>(sizeof(TargetNtPath) / sizeof(TargetNtPath[0]))))
        {
            return false;
        }

        {
            UNICODE_STRING SourceFileName = {};
            InitUnicodeStringFromNtPath(&SourceFileName, SourceNtPath);

            NativeNt::ObjectAttributes SourceAttributes = {};
            SourceAttributes.Length = sizeof(SourceAttributes);
            SourceAttributes.ObjectName = &SourceFileName;
            SourceAttributes.Attributes = NativeNt::ObjectCaseInsensitive;
            NativeNt::NtDeleteFile(&SourceAttributes);
        }

        {
            UNICODE_STRING TargetFileName = {};
            InitUnicodeStringFromNtPath(&TargetFileName, TargetNtPath);

            NativeNt::ObjectAttributes TargetAttributes = {};
            TargetAttributes.Length = sizeof(TargetAttributes);
            TargetAttributes.ObjectName = &TargetFileName;
            TargetAttributes.Attributes = NativeNt::ObjectCaseInsensitive;
            NativeNt::NtDeleteFile(&TargetAttributes);
        }

        UNICODE_STRING SourceFileName = {};
        InitUnicodeStringFromNtPath(&SourceFileName, SourceNtPath);

        NativeNt::ObjectAttributes SourceAttributes = {};
        SourceAttributes.Length = sizeof(SourceAttributes);
        SourceAttributes.RootDirectory = nullptr;
        SourceAttributes.ObjectName = &SourceFileName;
        SourceAttributes.Attributes = NativeNt::ObjectCaseInsensitive;
        SourceAttributes.SecurityDescriptor = nullptr;
        SourceAttributes.SecurityQualityOfService = nullptr;

        HANDLE SourceFileHandle = nullptr;
        NativeNt::IoStatusBlock CreateStatusBlock = {};
        NativeNt::NtStatus Status = NativeNt::ZwCreateFile(
            &SourceFileHandle,
            GENERIC_WRITE | DELETE | SYNCHRONIZE,
            &SourceAttributes,
            &CreateStatusBlock,
            nullptr,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NativeNt::FileOverwriteIf,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile,
            nullptr,
            0);
        if (!NativeNt::IsSuccess(Status) || SourceFileHandle == nullptr)
        {
            return false;
        }

        const char Message[] = "MyNtExample: NtSetInformationFile rename\r\n";
        NativeNt::IoStatusBlock WriteStatusBlock = {};
        Status = NativeNt::NtWriteFile(
            SourceFileHandle,
            nullptr,
            nullptr,
            nullptr,
            &WriteStatusBlock,
            Message,
            static_cast<ULONG>(sizeof(Message) - 1),
            nullptr,
            nullptr);
        if (!NativeNt::IsSuccess(Status))
        {
            NativeNt::NtClose(SourceFileHandle);
            return false;
        }

        ULONG TargetNameByteLength = 0;
        if (!GetWideTextByteLength(TargetNtPath, &TargetNameByteLength))
        {
            NativeNt::NtClose(SourceFileHandle);
            return false;
        }

        constexpr ULONG RenameBufferSize = sizeof(FileRenameInformation) + ((MAX_PATH + 64) * sizeof(wchar_t));
        alignas(FileRenameInformation) unsigned char RenameBuffer[RenameBufferSize] = {};
        if (offsetof(FileRenameInformation, FileName) + TargetNameByteLength > RenameBufferSize)
        {
            NativeNt::NtClose(SourceFileHandle);
            return false;
        }

        auto* RenameInformation = reinterpret_cast<FileRenameInformation*>(RenameBuffer);
        RenameInformation->ReplaceIfExists = TRUE;
        RenameInformation->RootDirectory = nullptr;
        RenameInformation->FileNameLength = TargetNameByteLength;
        CopyWideTextBytes(RenameInformation->FileName, TargetNtPath, TargetNameByteLength);

        NativeNt::IoStatusBlock RenameStatusBlock = {};
        Status = NativeNt::NtSetInformationFile(
            SourceFileHandle,
            &RenameStatusBlock,
            RenameInformation,
            static_cast<ULONG>(offsetof(FileRenameInformation, FileName) + TargetNameByteLength),
            NativeNt::FILE_INFORMATION_CLASS::FileRenameInformation);

        const NativeNt::NtStatus CloseSourceStatus = NativeNt::NtClose(SourceFileHandle);
        if (!NativeNt::IsSuccess(Status) || !NativeNt::IsSuccess(CloseSourceStatus))
        {
            return false;
        }

        UNICODE_STRING TargetFileName = {};
        InitUnicodeStringFromNtPath(&TargetFileName, TargetNtPath);

        NativeNt::ObjectAttributes TargetAttributes = {};
        TargetAttributes.Length = sizeof(TargetAttributes);
        TargetAttributes.RootDirectory = nullptr;
        TargetAttributes.ObjectName = &TargetFileName;
        TargetAttributes.Attributes = NativeNt::ObjectCaseInsensitive;
        TargetAttributes.SecurityDescriptor = nullptr;
        TargetAttributes.SecurityQualityOfService = nullptr;

        HANDLE TargetFileHandle = nullptr;
        NativeNt::IoStatusBlock OpenStatusBlock = {};
        Status = NativeNt::ZwOpenFile(
            &TargetFileHandle,
            GENERIC_READ | SYNCHRONIZE,
            &TargetAttributes,
            &OpenStatusBlock,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile);

        if (TargetFileHandle != nullptr)
        {
            NativeNt::NtClose(TargetFileHandle);
        }

        NativeNt::NtDeleteFile(&TargetAttributes);
        return NativeNt::IsSuccess(Status);
    }

    // 示例：创建一个临时文件，然后直接调用 NtDeleteFile 删除它，并再次打开确认删除成功。
    bool DeleteFileExample()
    {
        wchar_t NtPath[MAX_PATH + 64] = {};
        if (!BuildCurrentDirectoryNtPath(DeleteFileName, NtPath, static_cast<std::uint32_t>(sizeof(NtPath) / sizeof(NtPath[0]))))
        {
            return false;
        }

        UNICODE_STRING FileName = {};
        InitUnicodeStringFromNtPath(&FileName, NtPath);

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);
        Attributes.RootDirectory = nullptr;
        Attributes.ObjectName = &FileName;
        Attributes.Attributes = NativeNt::ObjectCaseInsensitive;
        Attributes.SecurityDescriptor = nullptr;
        Attributes.SecurityQualityOfService = nullptr;

        HANDLE FileHandle = nullptr;
        NativeNt::IoStatusBlock CreateStatusBlock = {};
        NativeNt::NtStatus Status = NativeNt::ZwCreateFile(
            &FileHandle,
            GENERIC_WRITE | SYNCHRONIZE,
            &Attributes,
            &CreateStatusBlock,
            nullptr,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileOverwriteIf,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile,
            nullptr,
            0);
        if (!NativeNt::IsSuccess(Status) || FileHandle == nullptr)
        {
            return false;
        }

        const char Message[] = "MyNtExample: NtDeleteFile\r\n";
        NativeNt::IoStatusBlock WriteStatusBlock = {};
        Status = NativeNt::NtWriteFile(
            FileHandle,
            nullptr,
            nullptr,
            nullptr,
            &WriteStatusBlock,
            Message,
            static_cast<ULONG>(sizeof(Message) - 1),
            nullptr,
            nullptr);

        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(FileHandle);
        if (!NativeNt::IsSuccess(Status) || !NativeNt::IsSuccess(CloseStatus))
        {
            return false;
        }

        Status = NativeNt::NtDeleteFile(&Attributes);
        if (!NativeNt::IsSuccess(Status))
        {
            return false;
        }

        HANDLE OpenCheckHandle = nullptr;
        NativeNt::IoStatusBlock OpenStatusBlock = {};
        Status = NativeNt::ZwOpenFile(
            &OpenCheckHandle,
            GENERIC_READ | SYNCHRONIZE,
            &Attributes,
            &OpenStatusBlock,
            FILE_SHARE_READ,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile);
        if (OpenCheckHandle != nullptr)
        {
            NativeNt::NtClose(OpenCheckHandle);
        }

        return !NativeNt::IsSuccess(Status);
    }

    // 示例：写入一个文件后，通过 NtQueryInformationFile(FileStandardInformation) 查询文件大小。
    bool QueryFileInformationExample()
    {
        wchar_t NtPath[MAX_PATH + 64] = {};
        if (!BuildCurrentDirectoryNtPath(QueryFileName, NtPath, static_cast<std::uint32_t>(sizeof(NtPath) / sizeof(NtPath[0]))))
        {
            return false;
        }

        UNICODE_STRING FileName = {};
        InitUnicodeStringFromNtPath(&FileName, NtPath);

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);
        Attributes.RootDirectory = nullptr;
        Attributes.ObjectName = &FileName;
        Attributes.Attributes = NativeNt::ObjectCaseInsensitive;
        Attributes.SecurityDescriptor = nullptr;
        Attributes.SecurityQualityOfService = nullptr;

        HANDLE FileHandle = nullptr;
        NativeNt::IoStatusBlock CreateStatusBlock = {};
        NativeNt::NtStatus Status = NativeNt::ZwCreateFile(
            &FileHandle,
            GENERIC_WRITE | SYNCHRONIZE,
            &Attributes,
            &CreateStatusBlock,
            nullptr,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileOverwriteIf,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile,
            nullptr,
            0);
        if (!NativeNt::IsSuccess(Status) || FileHandle == nullptr)
        {
            return false;
        }

        const char Message[] = "MyNtExample: NtQueryInformationFile\r\n";
        NativeNt::IoStatusBlock WriteStatusBlock = {};
        Status = NativeNt::NtWriteFile(
            FileHandle,
            nullptr,
            nullptr,
            nullptr,
            &WriteStatusBlock,
            Message,
            static_cast<ULONG>(sizeof(Message) - 1),
            nullptr,
            nullptr);
        NativeNt::NtClose(FileHandle);
        if (!NativeNt::IsSuccess(Status))
        {
            NativeNt::NtDeleteFile(&Attributes);
            return false;
        }

        FileHandle = nullptr;
        NativeNt::IoStatusBlock OpenStatusBlock = {};
        Status = NativeNt::ZwOpenFile(
            &FileHandle,
            GENERIC_READ | SYNCHRONIZE,
            &Attributes,
            &OpenStatusBlock,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile);
        if (!NativeNt::IsSuccess(Status) || FileHandle == nullptr)
        {
            NativeNt::NtDeleteFile(&Attributes);
            return false;
        }

        FileStandardInformation StandardInformation = {};
        NativeNt::IoStatusBlock QueryStatusBlock = {};
        Status = NativeNt::NtQueryInformationFile(
            FileHandle,
            &QueryStatusBlock,
            &StandardInformation,
            sizeof(StandardInformation),
            NativeNt::FILE_INFORMATION_CLASS::FileStandardInformation);

        NativeNt::NtClose(FileHandle);
        NativeNt::NtDeleteFile(&Attributes);

        return NativeNt::IsSuccess(Status) &&
            StandardInformation.EndOfFile.QuadPart == sizeof(Message) - 1 &&
            !StandardInformation.Directory;
    }

    // 示例：使用 NtReadFile 从源文件读取，再用 NtWriteFile 写入目标文件，实现一次简单复制。
    bool CopyFileExample()
    {
        wchar_t SourceNtPath[MAX_PATH + 64] = {};
        wchar_t TargetNtPath[MAX_PATH + 64] = {};
        if (!BuildCurrentDirectoryNtPath(CopySourceFileName, SourceNtPath, static_cast<std::uint32_t>(sizeof(SourceNtPath) / sizeof(SourceNtPath[0]))) ||
            !BuildCurrentDirectoryNtPath(CopyTargetFileName, TargetNtPath, static_cast<std::uint32_t>(sizeof(TargetNtPath) / sizeof(TargetNtPath[0]))))
        {
            return false;
        }

        UNICODE_STRING SourceFileName = {};
        InitUnicodeStringFromNtPath(&SourceFileName, SourceNtPath);

        NativeNt::ObjectAttributes SourceAttributes = {};
        SourceAttributes.Length = sizeof(SourceAttributes);
        SourceAttributes.RootDirectory = nullptr;
        SourceAttributes.ObjectName = &SourceFileName;
        SourceAttributes.Attributes = NativeNt::ObjectCaseInsensitive;
        SourceAttributes.SecurityDescriptor = nullptr;
        SourceAttributes.SecurityQualityOfService = nullptr;

        UNICODE_STRING TargetFileName = {};
        InitUnicodeStringFromNtPath(&TargetFileName, TargetNtPath);

        NativeNt::ObjectAttributes TargetAttributes = {};
        TargetAttributes.Length = sizeof(TargetAttributes);
        TargetAttributes.RootDirectory = nullptr;
        TargetAttributes.ObjectName = &TargetFileName;
        TargetAttributes.Attributes = NativeNt::ObjectCaseInsensitive;
        TargetAttributes.SecurityDescriptor = nullptr;
        TargetAttributes.SecurityQualityOfService = nullptr;

        NativeNt::NtDeleteFile(&SourceAttributes);
        NativeNt::NtDeleteFile(&TargetAttributes);

        HANDLE SourceHandle = nullptr;
        NativeNt::IoStatusBlock CreateSourceStatusBlock = {};
        NativeNt::NtStatus Status = NativeNt::ZwCreateFile(
            &SourceHandle,
            GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE,
            &SourceAttributes,
            &CreateSourceStatusBlock,
            nullptr,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileOverwriteIf,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile,
            nullptr,
            0);
        if (!NativeNt::IsSuccess(Status) || SourceHandle == nullptr)
        {
            return false;
        }

        const char Message[] = "MyNtExample: NtReadFile + NtWriteFile copy\r\n";
        NativeNt::IoStatusBlock WriteSourceStatusBlock = {};
        Status = NativeNt::NtWriteFile(
            SourceHandle,
            nullptr,
            nullptr,
            nullptr,
            &WriteSourceStatusBlock,
            Message,
            static_cast<ULONG>(sizeof(Message) - 1),
            nullptr,
            nullptr);
        NativeNt::NtClose(SourceHandle);
        if (!NativeNt::IsSuccess(Status))
        {
            NativeNt::NtDeleteFile(&SourceAttributes);
            return false;
        }

        SourceHandle = nullptr;
        NativeNt::IoStatusBlock OpenSourceStatusBlock = {};
        Status = NativeNt::ZwOpenFile(
            &SourceHandle,
            GENERIC_READ | SYNCHRONIZE,
            &SourceAttributes,
            &OpenSourceStatusBlock,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile);
        if (!NativeNt::IsSuccess(Status) || SourceHandle == nullptr)
        {
            NativeNt::NtDeleteFile(&SourceAttributes);
            return false;
        }

        HANDLE TargetHandle = nullptr;
        NativeNt::IoStatusBlock CreateTargetStatusBlock = {};
        Status = NativeNt::ZwCreateFile(
            &TargetHandle,
            GENERIC_WRITE | SYNCHRONIZE,
            &TargetAttributes,
            &CreateTargetStatusBlock,
            nullptr,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileOverwriteIf,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile,
            nullptr,
            0);
        if (!NativeNt::IsSuccess(Status) || TargetHandle == nullptr)
        {
            NativeNt::NtClose(SourceHandle);
            NativeNt::NtDeleteFile(&SourceAttributes);
            return false;
        }

        char Buffer[128] = {};
        NativeNt::IoStatusBlock ReadStatusBlock = {};
        Status = NativeNt::NtReadFile(
            SourceHandle,
            nullptr,
            nullptr,
            nullptr,
            &ReadStatusBlock,
            Buffer,
            sizeof(Buffer),
            nullptr,
            nullptr);
        if (NativeNt::IsSuccess(Status) && ReadStatusBlock.Information > 0)
        {
            NativeNt::IoStatusBlock WriteTargetStatusBlock = {};
            Status = NativeNt::NtWriteFile(
                TargetHandle,
                nullptr,
                nullptr,
                nullptr,
                &WriteTargetStatusBlock,
                Buffer,
                static_cast<ULONG>(ReadStatusBlock.Information),
                nullptr,
                nullptr);
        }

        NativeNt::NtClose(TargetHandle);
        NativeNt::NtClose(SourceHandle);

        HANDLE VerifyHandle = nullptr;
        NativeNt::IoStatusBlock VerifyOpenStatusBlock = {};
        const NativeNt::NtStatus VerifyStatus = NativeNt::ZwOpenFile(
            &VerifyHandle,
            GENERIC_READ | SYNCHRONIZE,
            &TargetAttributes,
            &VerifyOpenStatusBlock,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile);
        if (VerifyHandle != nullptr)
        {
            NativeNt::NtClose(VerifyHandle);
        }

        NativeNt::NtDeleteFile(&SourceAttributes);
        NativeNt::NtDeleteFile(&TargetAttributes);

        return NativeNt::IsSuccess(Status) && NativeNt::IsSuccess(VerifyStatus);
    }

    // 示例：使用 ZwCreateFile 创建目录，再用 NtSetInformationFile(FileDispositionInformation) 标记删除。
    bool CreateDeleteDirectoryExample()
    {
        wchar_t NtPath[MAX_PATH + 64] = {};
        if (!BuildCurrentDirectoryNtPath(DirectoryName, NtPath, static_cast<std::uint32_t>(sizeof(NtPath) / sizeof(NtPath[0]))))
        {
            return false;
        }

        UNICODE_STRING DirectoryNameString = {};
        InitUnicodeStringFromNtPath(&DirectoryNameString, NtPath);

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);
        Attributes.RootDirectory = nullptr;
        Attributes.ObjectName = &DirectoryNameString;
        Attributes.Attributes = NativeNt::ObjectCaseInsensitive;
        Attributes.SecurityDescriptor = nullptr;
        Attributes.SecurityQualityOfService = nullptr;

        HANDLE DirectoryHandle = nullptr;
        NativeNt::IoStatusBlock CreateStatusBlock = {};
        NativeNt::NtStatus Status = NativeNt::ZwCreateFile(
            &DirectoryHandle,
            FILE_LIST_DIRECTORY | DELETE | SYNCHRONIZE,
            &Attributes,
            &CreateStatusBlock,
            nullptr,
            FILE_ATTRIBUTE_DIRECTORY,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NativeNt::FileCreate,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileDirectoryFile,
            nullptr,
            0);
        if (!NativeNt::IsSuccess(Status) || DirectoryHandle == nullptr)
        {
            return false;
        }

        FileDispositionInformation Disposition = {};
        Disposition.DeleteFile = TRUE;

        NativeNt::IoStatusBlock SetStatusBlock = {};
        Status = NativeNt::NtSetInformationFile(
            DirectoryHandle,
            &SetStatusBlock,
            &Disposition,
            sizeof(Disposition),
            NativeNt::FILE_INFORMATION_CLASS::FileDispositionInformation);

        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(DirectoryHandle);
        if (!NativeNt::IsSuccess(Status) || !NativeNt::IsSuccess(CloseStatus))
        {
            return false;
        }

        HANDLE OpenCheckHandle = nullptr;
        NativeNt::IoStatusBlock OpenStatusBlock = {};
        Status = NativeNt::ZwOpenFile(
            &OpenCheckHandle,
            FILE_LIST_DIRECTORY | SYNCHRONIZE,
            &Attributes,
            &OpenStatusBlock,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileDirectoryFile);
        if (OpenCheckHandle != nullptr)
        {
            NativeNt::NtClose(OpenCheckHandle);
        }

        return !NativeNt::IsSuccess(Status);
    }

    // 示例：使用 NtAllocateVirtualMemory 分配内存，NtProtectVirtualMemory 修改保护属性，NtFreeVirtualMemory 释放。
    bool VirtualMemoryExample()
    {
        void* BaseAddress = nullptr;
        SIZE_T RegionSize = 0x1000;
        NativeNt::NtStatus Status = NativeNt::NtAllocateVirtualMemory(
            GetCurrentProcess(),
            &BaseAddress,
            0,
            &RegionSize,
            MEM_RESERVE | MEM_COMMIT,
            PAGE_READWRITE);
        if (!NativeNt::IsSuccess(Status) || BaseAddress == nullptr)
        {
            return false;
        }

        auto* Bytes = static_cast<unsigned char*>(BaseAddress);
        Bytes[0] = 0x41;
        Bytes[1] = 0x42;
        Bytes[2] = 0x43;

        void* ProtectBase = BaseAddress;
        SIZE_T ProtectSize = RegionSize;
        ULONG OldProtect = 0;
        Status = NativeNt::NtProtectVirtualMemory(
            GetCurrentProcess(),
            &ProtectBase,
            &ProtectSize,
            PAGE_READONLY,
            &OldProtect);

        void* FreeBase = BaseAddress;
        SIZE_T FreeSize = 0;
        const NativeNt::NtStatus FreeStatus = NativeNt::NtFreeVirtualMemory(
            GetCurrentProcess(),
            &FreeBase,
            &FreeSize,
            MEM_RELEASE);

        return NativeNt::IsSuccess(Status) && NativeNt::IsSuccess(FreeStatus);
    }

    // 示例：先分配一段虚拟内存，再用 NtQueryVirtualMemory 查询这段内存的 MEMORY_BASIC_INFORMATION。
    bool QueryVirtualMemoryExample()
    {
        void* BaseAddress = nullptr;
        SIZE_T RegionSize = 0x1000;
        NativeNt::NtStatus Status = NativeNt::NtAllocateVirtualMemory(
            GetCurrentProcess(),
            &BaseAddress,
            0,
            &RegionSize,
            MEM_RESERVE | MEM_COMMIT,
            PAGE_READWRITE);
        if (!NativeNt::IsSuccess(Status) || BaseAddress == nullptr)
        {
            return false;
        }

        MEMORY_BASIC_INFORMATION MemoryInformation = {};
        SIZE_T ReturnLength = 0;
        Status = NativeNt::NtQueryVirtualMemory(
            GetCurrentProcess(),
            BaseAddress,
            NativeNt::MEMORY_INFORMATION_CLASS::MemoryBasicInformation,
            &MemoryInformation,
            sizeof(MemoryInformation),
            &ReturnLength);

        void* FreeBase = BaseAddress;
        SIZE_T FreeSize = 0;
        const NativeNt::NtStatus FreeStatus = NativeNt::NtFreeVirtualMemory(
            GetCurrentProcess(),
            &FreeBase,
            &FreeSize,
            MEM_RELEASE);

        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(FreeStatus) &&
            MemoryInformation.BaseAddress == BaseAddress &&
            MemoryInformation.RegionSize >= 0x1000;
    }

    // 示例：构造 CLIENT_ID 和 OBJECT_ATTRIBUTES，然后通过 NtOpenProcess 打开当前进程。
    bool OpenProcessExample()
    {
        NativeNt::ClientId ClientId = {};
        ClientId.UniqueProcess = reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(GetCurrentProcessId()));
        ClientId.UniqueThread = nullptr;

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);
        Attributes.RootDirectory = nullptr;
        Attributes.ObjectName = nullptr;
        Attributes.Attributes = 0;
        Attributes.SecurityDescriptor = nullptr;
        Attributes.SecurityQualityOfService = nullptr;

        HANDLE ProcessHandle = nullptr;
        const NativeNt::NtStatus Status = NativeNt::NtOpenProcess(
            &ProcessHandle,
            PROCESS_QUERY_LIMITED_INFORMATION,
            &Attributes,
            &ClientId);

        const NativeNt::NtStatus CloseStatus = ProcessHandle != nullptr
            ? NativeNt::NtClose(ProcessHandle)
            : NativeNt::StatusUnsuccessful;

        return NativeNt::IsSuccess(Status) && NativeNt::IsSuccess(CloseStatus);
    }

    // 示例：使用 NtReadVirtualMemory 从当前进程地址空间读取一个变量的值。
    bool ReadProcessMemoryExample()
    {
        const ULONG Value = 0x4E54504D;
        ULONG ReadBack = 0;
        SIZE_T BytesRead = 0;

        const NativeNt::NtStatus Status = NativeNt::NtReadVirtualMemory(
            GetCurrentProcess(),
            const_cast<ULONG*>(&Value),
            &ReadBack,
            sizeof(ReadBack),
            &BytesRead);

        return NativeNt::IsSuccess(Status) &&
            BytesRead == sizeof(ReadBack) &&
            ReadBack == Value;
    }

    // 示例：使用 NtWriteVirtualMemory 向当前进程地址空间写入一个变量的值。
    bool WriteProcessMemoryExample()
    {
        ULONG Value = 0;
        const ULONG NewValue = 0x4E545750;
        SIZE_T BytesWritten = 0;

        const NativeNt::NtStatus Status = NativeNt::NtWriteVirtualMemory(
            GetCurrentProcess(),
            &Value,
            &NewValue,
            sizeof(NewValue),
            &BytesWritten);

        return NativeNt::IsSuccess(Status) &&
            BytesWritten == sizeof(NewValue) &&
            Value == NewValue;
    }

    // 示例：使用 NtQueryInformationProcess(ProcessBasicInformation) 查询当前进程 PEB 和 PID。
    bool QueryProcessExample()
    {
        PROCESS_BASIC_INFORMATION BasicInformation = {};
        ULONG ReturnLength = 0;
        const NativeNt::NtStatus Status = NativeNt::NtQueryInformationProcess(
            GetCurrentProcess(),
            NativeNt::PROCESSINFOCLASS::ProcessBasicInformation,
            &BasicInformation,
            sizeof(BasicInformation),
            &ReturnLength);

        return NativeNt::IsSuccess(Status) &&
            BasicInformation.PebBaseAddress != nullptr &&
            BasicInformation.UniqueProcessId == GetCurrentProcessId();
    }

    // 示例：使用 RtlCreateProcessParametersEx 构造进程参数，然后直接调用 NtCreateUserProcess 创建 cmd.exe /c exit。
    // 这里重点展示 NtCreateUserProcess 需要的 PsCreateInfo、PsAttributeList、进程参数和句柄清理流程。
    bool CreateUserProcessExample()
    {
        RtlCreateProcessParametersExPtr RtlCreateProcessParametersEx = nullptr;
        RtlDestroyProcessParametersPtr RtlDestroyProcessParameters = nullptr;
        if (!GetRtlProcessParameterRoutines(&RtlCreateProcessParametersEx, &RtlDestroyProcessParameters))
        {
            return false;
        }

        wchar_t ImageDosPath[MAX_PATH] = {};
        wchar_t ImageNtPath[MAX_PATH + 8] = {};
        if (!BuildSystemFilePath(
            L"cmd.exe",
            ImageDosPath,
            static_cast<std::uint32_t>(sizeof(ImageDosPath) / sizeof(ImageDosPath[0])),
            ImageNtPath,
            static_cast<std::uint32_t>(sizeof(ImageNtPath) / sizeof(ImageNtPath[0]))))
        {
            return false;
        }

        wchar_t CommandLineText[(MAX_PATH * 2) + 32] = {};
        if (!BuildQuotedCommandLine(
            ImageDosPath,
            L"/c exit",
            CommandLineText,
            static_cast<std::uint32_t>(sizeof(CommandLineText) / sizeof(CommandLineText[0]))))
        {
            return false;
        }

        UNICODE_STRING ImagePathName = {};
        InitUnicodeStringFromNtPath(&ImagePathName, ImageNtPath);

        UNICODE_STRING CommandLine = {};
        InitUnicodeStringFromNtPath(&CommandLine, CommandLineText);

        PRTL_USER_PROCESS_PARAMETERS ProcessParameters = nullptr;
        NativeNt::NtStatus Status = RtlCreateProcessParametersEx(
            &ProcessParameters,
            &ImagePathName,
            nullptr,
            nullptr,
            &CommandLine,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            NativeNt::RtlUserProcessParametersNormalized);
        if (!NativeNt::IsSuccess(Status) || ProcessParameters == nullptr)
        {
            return false;
        }

        NativeNt::PsCreateInfo CreateInfo = {};
        CreateInfo.Size = sizeof(CreateInfo);
        CreateInfo.State = NativeNt::PsCreateState::InitialState;

        NativeNt::PsAttributeList AttributeList = {};
        AttributeList.TotalLength = sizeof(AttributeList);
        AttributeList.Attributes[0].Attribute = NativeNt::PsAttributeImageName;
        AttributeList.Attributes[0].Size = ImagePathName.Length;
        AttributeList.Attributes[0].ValuePtr = ImagePathName.Buffer;
        AttributeList.Attributes[0].ReturnLength = nullptr;

        HANDLE ProcessHandle = nullptr;
        HANDLE ThreadHandle = nullptr;
        Status = NativeNt::NtCreateUserProcess(
            &ProcessHandle,
            &ThreadHandle,
            PROCESS_ALL_ACCESS,
            THREAD_ALL_ACCESS,
            nullptr,
            nullptr,
            0,
            0,
            ProcessParameters,
            &CreateInfo,
            &AttributeList);

        RtlDestroyProcessParameters(ProcessParameters);

        if (!NativeNt::IsSuccess(Status) || ProcessHandle == nullptr || ThreadHandle == nullptr)
        {
            if (ThreadHandle != nullptr)
            {
                NativeNt::NtClose(ThreadHandle);
            }
            if (ProcessHandle != nullptr)
            {
                NativeNt::NtClose(ProcessHandle);
            }
            return false;
        }

        LARGE_INTEGER Timeout = {};
        Timeout.QuadPart = -5LL * 1000LL * 1000LL * 10LL;
        Status = NativeNt::NtWaitForSingleObject(
            ProcessHandle,
            FALSE,
            &Timeout);
        if (Status == NativeNt::StatusTimeout)
        {
            NativeNt::NtTerminateProcess(ProcessHandle, NativeNt::StatusSuccess);
            Status = NativeNt::StatusUnsuccessful;
        }

        const NativeNt::NtStatus CloseThreadStatus = NativeNt::NtClose(ThreadHandle);
        const NativeNt::NtStatus CloseProcessStatus = NativeNt::NtClose(ProcessHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(CloseThreadStatus) &&
            NativeNt::IsSuccess(CloseProcessStatus);
    }

    // 示例：先用 NtCreateUserProcess 创建挂起的 cmd.exe 子进程，再用 NtTerminateProcess 主动结束它。
    // 这个示例展示“创建进程句柄 -> 终止进程 -> 等待终止完成 -> 关闭句柄”的完整清理流程。
    bool TerminateProcessExample()
    {
        RtlCreateProcessParametersExPtr RtlCreateProcessParametersEx = nullptr;
        RtlDestroyProcessParametersPtr RtlDestroyProcessParameters = nullptr;
        if (!GetRtlProcessParameterRoutines(&RtlCreateProcessParametersEx, &RtlDestroyProcessParameters))
        {
            return false;
        }

        wchar_t ImageDosPath[MAX_PATH] = {};
        wchar_t ImageNtPath[MAX_PATH + 8] = {};
        if (!BuildSystemFilePath(
            L"cmd.exe",
            ImageDosPath,
            static_cast<std::uint32_t>(sizeof(ImageDosPath) / sizeof(ImageDosPath[0])),
            ImageNtPath,
            static_cast<std::uint32_t>(sizeof(ImageNtPath) / sizeof(ImageNtPath[0]))))
        {
            return false;
        }

        wchar_t CommandLineText[(MAX_PATH * 2) + 32] = {};
        if (!BuildQuotedCommandLine(
            ImageDosPath,
            L"/c exit",
            CommandLineText,
            static_cast<std::uint32_t>(sizeof(CommandLineText) / sizeof(CommandLineText[0]))))
        {
            return false;
        }

        UNICODE_STRING ImagePathName = {};
        InitUnicodeStringFromNtPath(&ImagePathName, ImageNtPath);

        UNICODE_STRING CommandLine = {};
        InitUnicodeStringFromNtPath(&CommandLine, CommandLineText);

        PRTL_USER_PROCESS_PARAMETERS ProcessParameters = nullptr;
        NativeNt::NtStatus Status = RtlCreateProcessParametersEx(
            &ProcessParameters,
            &ImagePathName,
            nullptr,
            nullptr,
            &CommandLine,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            NativeNt::RtlUserProcessParametersNormalized);
        if (!NativeNt::IsSuccess(Status) || ProcessParameters == nullptr)
        {
            return false;
        }

        NativeNt::PsCreateInfo CreateInfo = {};
        CreateInfo.Size = sizeof(CreateInfo);
        CreateInfo.State = NativeNt::PsCreateState::InitialState;

        NativeNt::PsAttributeList AttributeList = {};
        AttributeList.TotalLength = sizeof(AttributeList);
        AttributeList.Attributes[0].Attribute = NativeNt::PsAttributeImageName;
        AttributeList.Attributes[0].Size = ImagePathName.Length;
        AttributeList.Attributes[0].ValuePtr = ImagePathName.Buffer;
        AttributeList.Attributes[0].ReturnLength = nullptr;

        HANDLE ProcessHandle = nullptr;
        HANDLE ThreadHandle = nullptr;
        Status = NativeNt::NtCreateUserProcess(
            &ProcessHandle,
            &ThreadHandle,
            PROCESS_ALL_ACCESS,
            THREAD_ALL_ACCESS,
            nullptr,
            nullptr,
            0,
            NativeNt::ThreadCreateFlagsCreateSuspended,
            ProcessParameters,
            &CreateInfo,
            &AttributeList);

        RtlDestroyProcessParameters(ProcessParameters);

        if (!NativeNt::IsSuccess(Status) || ProcessHandle == nullptr || ThreadHandle == nullptr)
        {
            if (ThreadHandle != nullptr)
            {
                NativeNt::NtClose(ThreadHandle);
            }
            if (ProcessHandle != nullptr)
            {
                NativeNt::NtClose(ProcessHandle);
            }
            return false;
        }

        Status = NativeNt::NtTerminateProcess(ProcessHandle, NativeNt::StatusSuccess);
        if (NativeNt::IsSuccess(Status))
        {
            NativeNt::NtWaitForSingleObject(ProcessHandle, FALSE, nullptr);
        }

        const NativeNt::NtStatus CloseThreadStatus = NativeNt::NtClose(ThreadHandle);
        const NativeNt::NtStatus CloseProcessStatus = NativeNt::NtClose(ProcessHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(CloseThreadStatus) &&
            NativeNt::IsSuccess(CloseProcessStatus);
    }

    // 示例：构造线程 CLIENT_ID，然后通过 NtOpenThread 打开当前线程。
    bool OpenThreadExample()
    {
        NativeNt::ClientId ClientId = {};
        ClientId.UniqueProcess = nullptr;
        ClientId.UniqueThread = reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(GetCurrentThreadId()));

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);

        HANDLE ThreadHandle = nullptr;
        const NativeNt::NtStatus Status = NativeNt::NtOpenThread(
            &ThreadHandle,
            THREAD_QUERY_LIMITED_INFORMATION,
            &Attributes,
            &ClientId);

        const NativeNt::NtStatus CloseStatus = ThreadHandle != nullptr
            ? NativeNt::NtClose(ThreadHandle)
            : NativeNt::StatusUnsuccessful;

        return NativeNt::IsSuccess(Status) && NativeNt::IsSuccess(CloseStatus);
    }

    // 示例：使用 NtQueryInformationThread(ThreadBasicInformation) 查询当前线程 TEB、PID、TID。
    bool QueryThreadInformationExample()
    {
        NativeNt::ClientId ClientId = {};
        ClientId.UniqueProcess = nullptr;
        ClientId.UniqueThread = reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(GetCurrentThreadId()));

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);

        HANDLE ThreadHandle = nullptr;
        NativeNt::NtStatus Status = NativeNt::NtOpenThread(
            &ThreadHandle,
            THREAD_QUERY_INFORMATION,
            &Attributes,
            &ClientId);
        if (!NativeNt::IsSuccess(Status) || ThreadHandle == nullptr)
        {
            return false;
        }

        NativeThreadBasicInformation ThreadInformation = {};
        ULONG ReturnLength = 0;
        Status = NativeNt::NtQueryInformationThread(
            ThreadHandle,
            NativeNt::THREADINFOCLASS::ThreadBasicInformation,
            &ThreadInformation,
            sizeof(ThreadInformation),
            &ReturnLength);

        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(ThreadHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(CloseStatus) &&
            reinterpret_cast<ULONG_PTR>(ThreadInformation.ClientId.UniqueProcess) == GetCurrentProcessId() &&
            reinterpret_cast<ULONG_PTR>(ThreadInformation.ClientId.UniqueThread) == GetCurrentThreadId() &&
            ThreadInformation.TebAddress != nullptr;
    }

    // 示例：使用 NtCreateThreadEx 创建普通线程，并用 NtWaitForSingleObject 等待线程执行完成。
    bool CreateThreadExample()
    {
        ThreadExampleValue = 0;

        HANDLE ThreadHandle = nullptr;
        NativeNt::NtStatus Status = NativeNt::NtCreateThreadEx(
            &ThreadHandle,
            THREAD_ALL_ACCESS,
            nullptr,
            GetCurrentProcess(),
            reinterpret_cast<void*>(&ThreadExampleRoutine),
            const_cast<LONG*>(&ThreadExampleValue),
            0,
            0,
            0,
            0,
            nullptr);
        if (!NativeNt::IsSuccess(Status) || ThreadHandle == nullptr)
        {
            return false;
        }

        Status = NativeNt::NtWaitForSingleObject(
            ThreadHandle,
            FALSE,
            nullptr);

        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(ThreadHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(CloseStatus) &&
            ThreadExampleValue == ThreadExampleCompletedValue;
    }

    // 示例：使用 NtCreateThreadEx 创建挂起线程，然后通过 NtResumeThread 恢复线程执行。
    bool SuspendResumeThreadExample()
    {
        ThreadExampleValue = 0;

        HANDLE ThreadHandle = nullptr;
        NativeNt::NtStatus Status = NativeNt::NtCreateThreadEx(
            &ThreadHandle,
            THREAD_ALL_ACCESS,
            nullptr,
            GetCurrentProcess(),
            reinterpret_cast<void*>(&ThreadExampleRoutine),
            const_cast<LONG*>(&ThreadExampleValue),
            NativeNt::ThreadCreateFlagsCreateSuspended,
            0,
            0,
            0,
            nullptr);
        if (!NativeNt::IsSuccess(Status) || ThreadHandle == nullptr)
        {
            return false;
        }

        ULONG PreviousSuspendCount = 0;
        Status = NativeNt::NtResumeThread(
            ThreadHandle,
            &PreviousSuspendCount);
        if (!NativeNt::IsSuccess(Status))
        {
            NativeNt::NtClose(ThreadHandle);
            return false;
        }

        Status = NativeNt::NtWaitForSingleObject(
            ThreadHandle,
            FALSE,
            nullptr);

        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(ThreadHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(CloseStatus) &&
            PreviousSuspendCount == 1 &&
            ThreadExampleValue == ThreadExampleCompletedValue;
    }

    // 示例：创建一个运行中的受控线程，用 NtSuspendThread 挂起它，再用 NtResumeThread 恢复并等待退出。
    bool SuspendThreadExample()
    {
        ControlledThreadExampleState = ControlledThreadInitial;

        HANDLE ThreadHandle = nullptr;
        NativeNt::NtStatus Status = NativeNt::NtCreateThreadEx(
            &ThreadHandle,
            THREAD_ALL_ACCESS,
            nullptr,
            GetCurrentProcess(),
            reinterpret_cast<void*>(&ControlledThreadRoutine),
            const_cast<LONG*>(&ControlledThreadExampleState),
            0,
            0,
            0,
            0,
            nullptr);
        if (!NativeNt::IsSuccess(Status) || ThreadHandle == nullptr)
        {
            return false;
        }

        if (!WaitForThreadState(&ControlledThreadExampleState, ControlledThreadRunning, 1000))
        {
            InterlockedExchange(const_cast<LONG*>(&ControlledThreadExampleState), ControlledThreadStopRequested);
            NativeNt::NtWaitForSingleObject(ThreadHandle, FALSE, nullptr);
            NativeNt::NtClose(ThreadHandle);
            return false;
        }

        ULONG PreviousSuspendCount = 0;
        Status = NativeNt::NtSuspendThread(
            ThreadHandle,
            &PreviousSuspendCount);
        if (!NativeNt::IsSuccess(Status))
        {
            InterlockedExchange(const_cast<LONG*>(&ControlledThreadExampleState), ControlledThreadStopRequested);
            NativeNt::NtWaitForSingleObject(ThreadHandle, FALSE, nullptr);
            NativeNt::NtClose(ThreadHandle);
            return false;
        }

        InterlockedExchange(const_cast<LONG*>(&ControlledThreadExampleState), ControlledThreadStopRequested);
        DelayMillisecondsByNt(20);
        const bool StillSuspended = ControlledThreadExampleState == ControlledThreadStopRequested;

        ULONG ResumeSuspendCount = 0;
        Status = NativeNt::NtResumeThread(
            ThreadHandle,
            &ResumeSuspendCount);
        if (!NativeNt::IsSuccess(Status))
        {
            NativeNt::NtClose(ThreadHandle);
            return false;
        }

        const NativeNt::NtStatus WaitStatus = NativeNt::NtWaitForSingleObject(
            ThreadHandle,
            FALSE,
            nullptr);
        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(ThreadHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(WaitStatus) &&
            NativeNt::IsSuccess(CloseStatus) &&
            StillSuspended &&
            PreviousSuspendCount == 0 &&
            ResumeSuspendCount == 1 &&
            ControlledThreadExampleState == ControlledThreadStopped;
    }

    // 示例：创建挂起线程，然后用 NtGetContextThread 读取线程 CONTEXT，最后恢复线程并等待退出。
    bool GetContextThreadExample()
    {
        ThreadExampleValue = 0;

        HANDLE ThreadHandle = nullptr;
        NativeNt::NtStatus Status = NativeNt::NtCreateThreadEx(
            &ThreadHandle,
            THREAD_ALL_ACCESS,
            nullptr,
            GetCurrentProcess(),
            reinterpret_cast<void*>(&ThreadExampleRoutine),
            const_cast<LONG*>(&ThreadExampleValue),
            NativeNt::ThreadCreateFlagsCreateSuspended,
            0,
            0,
            0,
            nullptr);
        if (!NativeNt::IsSuccess(Status) || ThreadHandle == nullptr)
        {
            return false;
        }

        CONTEXT ThreadContext = {};
        ThreadContext.ContextFlags = CONTEXT_CONTROL;
        Status = NativeNt::NtGetContextThread(
            ThreadHandle,
            &ThreadContext);
        if (!NativeNt::IsSuccess(Status))
        {
            NativeNt::NtClose(ThreadHandle);
            return false;
        }

        ULONG ResumeSuspendCount = 0;
        const NativeNt::NtStatus ResumeStatus = NativeNt::NtResumeThread(
            ThreadHandle,
            &ResumeSuspendCount);
        const NativeNt::NtStatus WaitStatus = NativeNt::NtWaitForSingleObject(
            ThreadHandle,
            FALSE,
            nullptr);
        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(ThreadHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(ResumeStatus) &&
            NativeNt::IsSuccess(WaitStatus) &&
            NativeNt::IsSuccess(CloseStatus) &&
            ResumeSuspendCount == 1 &&
            ThreadExampleValue == ThreadExampleCompletedValue;
    }

    // 示例：创建挂起线程，先用 NtGetContextThread 读取 CONTEXT，再用 NtSetContextThread 原样写回。
    bool SetContextThreadExample()
    {
        ThreadExampleValue = 0;

        HANDLE ThreadHandle = nullptr;
        NativeNt::NtStatus Status = NativeNt::NtCreateThreadEx(
            &ThreadHandle,
            THREAD_ALL_ACCESS,
            nullptr,
            GetCurrentProcess(),
            reinterpret_cast<void*>(&ThreadExampleRoutine),
            const_cast<LONG*>(&ThreadExampleValue),
            NativeNt::ThreadCreateFlagsCreateSuspended,
            0,
            0,
            0,
            nullptr);
        if (!NativeNt::IsSuccess(Status) || ThreadHandle == nullptr)
        {
            return false;
        }

        CONTEXT ThreadContext = {};
        ThreadContext.ContextFlags = CONTEXT_CONTROL;
        Status = NativeNt::NtGetContextThread(
            ThreadHandle,
            &ThreadContext);
        if (NativeNt::IsSuccess(Status))
        {
            Status = NativeNt::NtSetContextThread(
                ThreadHandle,
                &ThreadContext);
        }

        ULONG ResumeSuspendCount = 0;
        const NativeNt::NtStatus ResumeStatus = NativeNt::NtResumeThread(
            ThreadHandle,
            &ResumeSuspendCount);
        const NativeNt::NtStatus WaitStatus = NativeNt::NtWaitForSingleObject(
            ThreadHandle,
            FALSE,
            nullptr);
        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(ThreadHandle);
        return NativeNt::IsSuccess(Status) &&
            NativeNt::IsSuccess(ResumeStatus) &&
            NativeNt::IsSuccess(WaitStatus) &&
            NativeNt::IsSuccess(CloseStatus) &&
            ResumeSuspendCount == 1 &&
            ThreadExampleValue == ThreadExampleCompletedValue;
    }

    // 示例：直接使用 NtDelayExecution 做一次短暂相对时间等待。
    bool DelayExecutionExample()
    {
        LARGE_INTEGER DelayInterval = {};
        DelayInterval.QuadPart = -10LL * 1000LL * 10LL;
        const NativeNt::NtStatus Status = NativeNt::NtDelayExecution(
            FALSE,
            &DelayInterval);

        return NativeNt::IsSuccess(Status);
    }

    // 示例：使用 NtOpenProcess 获得进程句柄，再通过 NtDuplicateObject 复制当前进程伪句柄。
    bool DuplicateHandleExample()
    {
        NativeNt::ClientId ClientId = {};
        ClientId.UniqueProcess = reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(GetCurrentProcessId()));
        ClientId.UniqueThread = nullptr;

        NativeNt::ObjectAttributes ProcessAttributes = {};
        ProcessAttributes.Length = sizeof(ProcessAttributes);

        HANDLE ProcessHandle = nullptr;
        NativeNt::NtStatus Status = NativeNt::NtOpenProcess(
            &ProcessHandle,
            PROCESS_DUP_HANDLE,
            &ProcessAttributes,
            &ClientId);
        if (!NativeNt::IsSuccess(Status) || ProcessHandle == nullptr)
        {
            return false;
        }

        HANDLE DuplicatedHandle = nullptr;
        Status = NativeNt::NtDuplicateObject(
            ProcessHandle,
            GetCurrentProcess(),
            ProcessHandle,
            &DuplicatedHandle,
            0,
            0,
            DUPLICATE_SAME_ACCESS);

        if (DuplicatedHandle != nullptr)
        {
            NativeNt::NtClose(DuplicatedHandle);
        }

        const NativeNt::NtStatus CloseStatus = NativeNt::NtClose(ProcessHandle);
        return NativeNt::IsSuccess(Status) && NativeNt::IsSuccess(CloseStatus);
    }

    // 示例：创建普通文件后，通过 NtFsControlFile 发送 FSCTL_GET_COMPRESSION 查询文件压缩格式。
    bool FsControlFileExample()
    {
        wchar_t NtPath[MAX_PATH + 64] = {};
        if (!BuildCurrentDirectoryNtPath(FsControlFileName, NtPath, static_cast<std::uint32_t>(sizeof(NtPath) / sizeof(NtPath[0]))))
        {
            return false;
        }

        UNICODE_STRING FileName = {};
        InitUnicodeStringFromNtPath(&FileName, NtPath);

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);
        Attributes.RootDirectory = nullptr;
        Attributes.ObjectName = &FileName;
        Attributes.Attributes = NativeNt::ObjectCaseInsensitive;
        Attributes.SecurityDescriptor = nullptr;
        Attributes.SecurityQualityOfService = nullptr;

        HANDLE FileHandle = nullptr;
        NativeNt::IoStatusBlock CreateStatusBlock = {};
        NativeNt::NtStatus Status = NativeNt::ZwCreateFile(
            &FileHandle,
            GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE,
            &Attributes,
            &CreateStatusBlock,
            nullptr,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileOverwriteIf,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile,
            nullptr,
            0);
        if (!NativeNt::IsSuccess(Status) || FileHandle == nullptr)
        {
            return false;
        }

        USHORT CompressionFormat = 0;
        NativeNt::IoStatusBlock FsControlStatusBlock = {};
        Status = NativeNt::NtFsControlFile(
            FileHandle,
            nullptr,
            nullptr,
            nullptr,
            &FsControlStatusBlock,
            FSCTL_GET_COMPRESSION,
            nullptr,
            0,
            &CompressionFormat,
            sizeof(CompressionFormat));

        NativeNt::NtClose(FileHandle);
        NativeNt::NtDeleteFile(&Attributes);

        return NativeNt::IsSuccess(Status) &&
            FsControlStatusBlock.Information == sizeof(CompressionFormat);
    }

    // 示例：创建文件句柄后，通过 NtQueryObject(ObjectNameInformation) 查询该句柄对应的对象名。
    bool QueryObjectNameExample()
    {
        wchar_t NtPath[MAX_PATH + 64] = {};
        if (!BuildCurrentDirectoryNtPath(ObjectNameFileName, NtPath, static_cast<std::uint32_t>(sizeof(NtPath) / sizeof(NtPath[0]))))
        {
            return false;
        }

        UNICODE_STRING FileName = {};
        InitUnicodeStringFromNtPath(&FileName, NtPath);

        NativeNt::ObjectAttributes Attributes = {};
        Attributes.Length = sizeof(Attributes);
        Attributes.RootDirectory = nullptr;
        Attributes.ObjectName = &FileName;
        Attributes.Attributes = NativeNt::ObjectCaseInsensitive;
        Attributes.SecurityDescriptor = nullptr;
        Attributes.SecurityQualityOfService = nullptr;

        HANDLE FileHandle = nullptr;
        NativeNt::IoStatusBlock CreateStatusBlock = {};
        NativeNt::NtStatus Status = NativeNt::ZwCreateFile(
            &FileHandle,
            GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE,
            &Attributes,
            &CreateStatusBlock,
            nullptr,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            NativeNt::FileOverwriteIf,
            NativeNt::FileSynchronousIoNonAlert | NativeNt::FileNonDirectoryFile,
            nullptr,
            0);
        if (!NativeNt::IsSuccess(Status) || FileHandle == nullptr)
        {
            return false;
        }

        alignas(UNICODE_STRING) unsigned char QueryBuffer[1024] = {};
        ULONG ReturnLength = 0;
        Status = NativeNt::NtQueryObject(
            FileHandle,
            NativeNt::OBJECT_INFORMATION_CLASS::ObjectNameInformation,
            QueryBuffer,
            sizeof(QueryBuffer),
            &ReturnLength);

        const auto* ObjectName = reinterpret_cast<const ObjectNameInformation*>(QueryBuffer);
        const bool NameLooksValid = ObjectName->Name.Buffer != nullptr &&
            ObjectName->Name.Length > 0 &&
            ObjectName->Name.Buffer[0] == L'\\';

        NativeNt::NtClose(FileHandle);
        NativeNt::NtDeleteFile(&Attributes);

        return NativeNt::IsSuccess(Status) && NameLooksValid;
    }

    // 示例：使用 NtCreateSection 创建匿名 section 对象，然后用 NtClose 关闭 section 句柄。
    bool CreateSectionExample()
    {
        LARGE_INTEGER MaximumSize = {};
        MaximumSize.QuadPart = 0x1000;

        HANDLE SectionHandle = nullptr;
        const NativeNt::NtStatus Status = NativeNt::NtCreateSection(
            &SectionHandle,
            SECTION_ALL_ACCESS,
            nullptr,
            &MaximumSize,
            PAGE_READWRITE,
            SEC_COMMIT,
            nullptr);

        const NativeNt::NtStatus CloseStatus = SectionHandle != nullptr
            ? NativeNt::NtClose(SectionHandle)
            : NativeNt::StatusUnsuccessful;

        return NativeNt::IsSuccess(Status) && NativeNt::IsSuccess(CloseStatus);
    }

    // 清理：删除所有示例函数可能遗留的测试文件。
    void CleanupExampleFiles()
    {
        const wchar_t* FileNames[] =
        {
            WriteFileName,
            MoveSourceFileName,
            MoveTargetFileName,
            DeleteFileName,
            QueryFileName,
            CopySourceFileName,
            CopyTargetFileName,
            FsControlFileName,
            ObjectNameFileName,
        };

        for (const wchar_t* FileNameText : FileNames)
        {
            wchar_t NtPath[MAX_PATH + 64] = {};
            if (BuildCurrentDirectoryNtPath(FileNameText, NtPath, static_cast<std::uint32_t>(sizeof(NtPath) / sizeof(NtPath[0]))))
            {
                UNICODE_STRING FileName = {};
                InitUnicodeStringFromNtPath(&FileName, NtPath);

                NativeNt::ObjectAttributes Attributes = {};
                Attributes.Length = sizeof(Attributes);
                Attributes.ObjectName = &FileName;
                Attributes.Attributes = NativeNt::ObjectCaseInsensitive;
                NativeNt::NtDeleteFile(&Attributes);
            }
        }
    }
}









