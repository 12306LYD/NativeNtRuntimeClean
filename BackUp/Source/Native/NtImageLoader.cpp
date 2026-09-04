
#include"NtImageLoader.h"



#include <Windows.h>

namespace NtLoader
{
    namespace
    {
        struct PeView
        {
            const std::uint8_t* Base;
            std::size_t Size;
            const IMAGE_DOS_HEADER* Dos;
            const IMAGE_FILE_HEADER* File;
            const IMAGE_OPTIONAL_HEADER32* Optional32;
            const IMAGE_OPTIONAL_HEADER64* Optional64;
            const IMAGE_SECTION_HEADER* Sections;
            WORD NumberOfSections;
            WORD SizeOfOptionalHeader;
            bool Is64;
        };

        void* CopyMemoryRaw(void* Destination, const void* Source, std::size_t Size)
        {
            auto* DestinationBytes = static_cast<unsigned char*>(Destination);
            const auto* SourceBytes = static_cast<const unsigned char*>(Source);

            while (Size-- != 0)
            {
                *DestinationBytes++ = *SourceBytes++;
            }

            return Destination;
        }

        bool AppendText(wchar_t* Buffer, std::uint32_t BufferCount, std::uint32_t* Length, const wchar_t* Text)
        {
            if (Buffer == nullptr || Length == nullptr || Text == nullptr)
            {
                return false;
            }

            std::uint32_t Current = *Length;
            while (*Text != L'\0')
            {
                if (Current + 1 >= BufferCount)
                {
                    return false;
                }

                Buffer[Current++] = *Text++;
            }

            Buffer[Current] = L'\0';
            *Length = Current;
            return true;
        }

        std::uint32_t HashExportName(const char* Value)
        {
            constexpr std::uint32_t FnvOffsetBasis = 2166136261u;
            constexpr std::uint32_t FnvPrime = 16777619u;

            if (Value == nullptr)
            {
                return 0;
            }

            std::uint32_t Hash = FnvOffsetBasis;
            while (*Value != '\0')
            {
                Hash ^= static_cast<unsigned char>(*Value);
                Hash *= FnvPrime;
                ++Value;
            }

            return Hash;
        }

        bool ParsePeView(const void* Base, std::size_t Size, PeView* View)
        {
            if (Base == nullptr || View == nullptr || Size < sizeof(IMAGE_DOS_HEADER))
            {
                return false;
            }

            const auto* Bytes = static_cast<const std::uint8_t*>(Base);
            const auto* Dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(Bytes);
            if (Dos->e_magic != IMAGE_DOS_SIGNATURE || Dos->e_lfanew <= 0)
            {
                return false;
            }

            const std::size_t NtOffset = static_cast<std::size_t>(Dos->e_lfanew);
            if (NtOffset + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) > Size)
            {
                return false;
            }

            const auto* NtSignature = reinterpret_cast<const DWORD*>(Bytes + NtOffset);
            if (*NtSignature != IMAGE_NT_SIGNATURE)
            {
                return false;
            }

            const auto* File = reinterpret_cast<const IMAGE_FILE_HEADER*>(Bytes + NtOffset + sizeof(DWORD));
            const std::size_t OptionalOffset = NtOffset + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER);
            if (OptionalOffset + File->SizeOfOptionalHeader > Size)
            {
                return false;
            }

            const auto* Optional32 = reinterpret_cast<const IMAGE_OPTIONAL_HEADER32*>(Bytes + OptionalOffset);
            const auto* Optional64 = reinterpret_cast<const IMAGE_OPTIONAL_HEADER64*>(Bytes + OptionalOffset);
            const auto* Sections = reinterpret_cast<const IMAGE_SECTION_HEADER*>(Bytes + OptionalOffset + File->SizeOfOptionalHeader);
            if (OptionalOffset + File->SizeOfOptionalHeader + sizeof(IMAGE_SECTION_HEADER) * File->NumberOfSections > Size)
            {
                return false;
            }

            View->Base = Bytes;
            View->Size = Size;
            View->Dos = Dos;
            View->File = File;
            View->Optional32 = Optional32;
            View->Optional64 = Optional64;
            View->Sections = Sections;
            View->NumberOfSections = File->NumberOfSections;
            View->SizeOfOptionalHeader = File->SizeOfOptionalHeader;
            if (Optional32->Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC &&
                Optional32->Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
            {
                return false;
            }

            View->Is64 = Optional32->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC;
            return true;
        }

        bool RvaToFileOffset(const PeView& View, DWORD Rva, DWORD* FileOffset)
        {
            if (FileOffset == nullptr)
            {
                return false;
            }

            for (WORD Index = 0; Index < View.NumberOfSections; ++Index)
            {
                const auto& Section = View.Sections[Index];
                const DWORD VirtualAddress = Section.VirtualAddress;
                const DWORD VirtualSize = Section.Misc.VirtualSize;
                const DWORD RawSize = Section.SizeOfRawData;
                const DWORD Span = VirtualSize > RawSize ? VirtualSize : RawSize;
                if (Rva >= VirtualAddress && Rva < VirtualAddress + Span)
                {
                    const DWORD Offset = Section.PointerToRawData + (Rva - VirtualAddress);
                    if (Offset >= View.Size)
                    {
                        return false;
                    }

                    *FileOffset = Offset;
                    return true;
                }
            }

            return false;
        }

        bool RvaToImageOffset(const PeView& View, DWORD Rva, DWORD* ImageOffset)
        {
            if (ImageOffset == nullptr)
            {
                return false;
            }

            for (WORD Index = 0; Index < View.NumberOfSections; ++Index)
            {
                const auto& Section = View.Sections[Index];
                const DWORD VirtualAddress = Section.VirtualAddress;
                const DWORD VirtualSize = Section.Misc.VirtualSize;
                const DWORD RawSize = Section.SizeOfRawData;
                const DWORD Span = VirtualSize > RawSize ? VirtualSize : RawSize;
                if (Rva >= VirtualAddress && Rva < VirtualAddress + Span)
                {
                    *ImageOffset = Rva;
                    return true;
                }
            }

            return false;
        }

        bool ReadEntireFile(const wchar_t* Path, void** Buffer, std::size_t* Size)
        {
            if (Path == nullptr || Buffer == nullptr || Size == nullptr)
            {
                return false;
            }

            *Buffer = nullptr;
            *Size = 0;

            HANDLE FileHandle = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (FileHandle == INVALID_HANDLE_VALUE)
            {
                return false;
            }

            LARGE_INTEGER FileSize = {};
            if (!GetFileSizeEx(FileHandle, &FileSize) || FileSize.QuadPart <= 0 || static_cast<unsigned long long>(FileSize.QuadPart) > SIZE_MAX)
            {
                CloseHandle(FileHandle);
                return false;
            }

            const std::size_t AllocSize = static_cast<std::size_t>(FileSize.QuadPart);
            void* Memory = VirtualAlloc(nullptr, AllocSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
            if (Memory == nullptr)
            {
                CloseHandle(FileHandle);
                return false;
            }

            std::uint8_t* Cursor = static_cast<std::uint8_t*>(Memory);
            std::size_t Remaining = AllocSize;
            while (Remaining != 0)
            {
                DWORD Chunk = 0;
                const DWORD ToRead = Remaining > 0xFFFFFFFFu ? 0xFFFFFFFFu : static_cast<DWORD>(Remaining);
                if (!ReadFile(FileHandle, Cursor, ToRead, &Chunk, nullptr) || Chunk == 0)
                {
                    VirtualFree(Memory, 0, MEM_RELEASE);
                    CloseHandle(FileHandle);
                    return false;
                }

                Cursor += Chunk;
                Remaining -= Chunk;
            }

            CloseHandle(FileHandle);
            *Buffer = Memory;
            *Size = AllocSize;
            return true;
        }

        bool GetNtDllPath(wchar_t* Buffer, std::uint32_t BufferCount)
        {
            if (Buffer == nullptr || BufferCount == 0)
            {
                return false;
            }

            wchar_t WindowsDirectory[MAX_PATH] = {};
            const UINT Length = GetWindowsDirectoryW(WindowsDirectory, MAX_PATH);
            if (Length == 0 || Length >= MAX_PATH)
            {
                return false;
            }

            std::uint32_t Current = 0;
            if (!AppendText(Buffer, BufferCount, &Current, WindowsDirectory))
            {
                return false;
            }

#if defined(_M_X64)
            return AppendText(Buffer, BufferCount, &Current, L"\\System32\\ntdll.dll");
#elif defined(_M_IX86)
            BOOL IsWow64 = FALSE;
            if (IsWow64Process(GetCurrentProcess(), &IsWow64) && IsWow64 != FALSE)
            {
                return AppendText(Buffer, BufferCount, &Current, L"\\SysWOW64\\ntdll.dll");
            }

            return AppendText(Buffer, BufferCount, &Current, L"\\System32\\ntdll.dll");
#else
            return false;
#endif
        }

        bool CopySectionData(const PeView& View, void* ImageBase)
        {
            for (WORD Index = 0; Index < View.NumberOfSections; ++Index)
            {
                const auto& Section = View.Sections[Index];
                if (Section.SizeOfRawData == 0)
                {
                    continue;
                }

                if (Section.PointerToRawData + Section.SizeOfRawData > View.Size)
                {
                    return false;
                }

                const auto* Source = View.Base + Section.PointerToRawData;
                auto* Destination = static_cast<std::uint8_t*>(ImageBase) + Section.VirtualAddress;
                CopyMemoryRaw(Destination, Source, Section.SizeOfRawData);
            }

            return true;
        }

        bool ApplyRelocations(const PeView& View, void* ImageBase, std::uintptr_t LoadedBase)
        {
            const DWORD RelocRva = View.Is64
                ? View.Optional64->DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC].VirtualAddress
                : View.Optional32->DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC].VirtualAddress;
            const DWORD RelocSize = View.Is64
                ? View.Optional64->DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size
                : View.Optional32->DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size;

            if (RelocRva == 0 || RelocSize == 0)
            {
                return true;
            }

            DWORD RelocOffset = 0;
            if (!RvaToFileOffset(View, RelocRva, &RelocOffset))
            {
                return false;
            }

            const auto* Cursor = View.Base + RelocOffset;
            const auto* End = Cursor + RelocSize;
            const std::uintptr_t Delta = LoadedBase - static_cast<std::uintptr_t>(View.Is64 ? View.Optional64->ImageBase : View.Optional32->ImageBase);

            while (Cursor + sizeof(IMAGE_BASE_RELOCATION) <= End)
            {
                const auto* Block = reinterpret_cast<const IMAGE_BASE_RELOCATION*>(Cursor);
                if (Block->SizeOfBlock == 0)
                {
                    break;
                }

                if (Cursor + Block->SizeOfBlock > End)
                {
                    return false;
                }

                const DWORD PageRva = Block->VirtualAddress;
                const DWORD EntryCount = (Block->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(WORD);
                const auto* Entries = reinterpret_cast<const WORD*>(Cursor + sizeof(IMAGE_BASE_RELOCATION));

                for (DWORD Index = 0; Index < EntryCount; ++Index)
                {
                    const WORD Entry = Entries[Index];
                    const WORD Type = Entry >> 12;
                    const WORD Offset = Entry & 0x0FFF;
                    if (PageRva + Offset >= (View.Is64 ? View.Optional64->SizeOfImage : View.Optional32->SizeOfImage))
                    {
                        return false;
                    }

                    auto* Patch = static_cast<std::uint8_t*>(ImageBase) + PageRva + Offset;

                    if (View.Is64)
                    {
                        if (Type == IMAGE_REL_BASED_DIR64)
                        {
                            auto* Value = reinterpret_cast<std::uintptr_t*>(Patch);
                            *Value += Delta;
                        }
                        else if (Type != IMAGE_REL_BASED_ABSOLUTE)
                        {
                            return false;
                        }
                    }
                    else
                    {
                        if (Type == IMAGE_REL_BASED_HIGHLOW)
                        {
                            auto* Value = reinterpret_cast<std::uint32_t*>(Patch);
                            *Value += static_cast<std::uint32_t>(Delta);
                        }
                        else if (Type != IMAGE_REL_BASED_ABSOLUTE)
                        {
                            return false;
                        }
                    }
                }

                Cursor += Block->SizeOfBlock;
            }

            return true;
        }

        bool GetExportDirectory(const PeView& View, DWORD* ExportRva, DWORD* ExportSize)
        {
            if (ExportRva == nullptr || ExportSize == nullptr)
            {
                return false;
            }

            const auto& Directory = View.Is64
                ? View.Optional64->DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT]
                : View.Optional32->DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
            if (Directory.VirtualAddress == 0 || Directory.Size == 0)
            {
                return false;
            }

            *ExportRva = Directory.VirtualAddress;
            *ExportSize = Directory.Size;
            return true;
        }
    }

    bool LoadCleanNtdllImage(void* RuntimeNtdllBase, LoadedNtImage* Image)
    {
        if (RuntimeNtdllBase == nullptr || Image == nullptr)
        {
            return false;
        }

        Image->ImageBase = nullptr;
        Image->SizeOfImage = 0;
        Image->OriginalImageBase = 0;
        Image->RuntimeImageBase = reinterpret_cast<std::uintptr_t>(RuntimeNtdllBase);

        wchar_t Path[MAX_PATH] = {};
        if (!GetNtDllPath(Path, static_cast<std::uint32_t>(sizeof(Path) / sizeof(Path[0]))))
        {
            return false;
        }

        void* RawFile = nullptr;
        std::size_t RawSize = 0;
        if (!ReadEntireFile(Path, &RawFile, &RawSize))
        {
            return false;
        }

        PeView View = {};
        if (!ParsePeView(RawFile, RawSize, &View))
        {
            VirtualFree(RawFile, 0, MEM_RELEASE);
            return false;
        }


        const std::size_t ImageSize = View.Is64 ? View.Optional64->SizeOfImage : View.Optional32->SizeOfImage;
        const std::size_t HeaderSize = View.Is64 ? View.Optional64->SizeOfHeaders : View.Optional32->SizeOfHeaders;
        const WORD ExpectedMachine =
#if defined(_M_X64)
            IMAGE_FILE_MACHINE_AMD64;
#elif defined(_M_IX86)
            IMAGE_FILE_MACHINE_I386;
#else
            0;
#endif
        if (View.File->Machine != ExpectedMachine || HeaderSize > RawSize || HeaderSize > ImageSize)
        {
            VirtualFree(RawFile, 0, MEM_RELEASE);
            return false;
        }

        void* CleanImage = VirtualAlloc(nullptr, ImageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (CleanImage == nullptr)
        {
            VirtualFree(RawFile, 0, MEM_RELEASE);
            return false;
        }

        CopyMemoryRaw(CleanImage, RawFile, HeaderSize);
        if (!CopySectionData(View, CleanImage))
        {
            VirtualFree(CleanImage, 0, MEM_RELEASE);
            VirtualFree(RawFile, 0, MEM_RELEASE);
            return false;
        }

        if (!ApplyRelocations(View, CleanImage, reinterpret_cast<std::uintptr_t>(RuntimeNtdllBase)))
        {
            VirtualFree(CleanImage, 0, MEM_RELEASE);
            VirtualFree(RawFile, 0, MEM_RELEASE);
            return false;
        }

        Image->ImageBase = CleanImage;
        Image->SizeOfImage = ImageSize;
        Image->OriginalImageBase = View.Is64 ? View.Optional64->ImageBase : View.Optional32->ImageBase;
        VirtualFree(RawFile, 0, MEM_RELEASE);
        return true;
    }

    void UnloadCleanNtdllImage(LoadedNtImage* Image)
    {
        if (Image == nullptr)
        {
            return;
        }

        if (Image->ImageBase != nullptr)
        {
            VirtualFree(Image->ImageBase, 0, MEM_RELEASE);
        }

        Image->ImageBase = nullptr;
        Image->SizeOfImage = 0;
        Image->OriginalImageBase = 0;
        Image->RuntimeImageBase = 0;
    }

    void* GetCleanExportRoutineAddressByHash(const LoadedNtImage& Image, uint32_t FunNameHash)
    {
        if (Image.ImageBase == nullptr)
        {
            return nullptr;
        }

        PeView View = {};
        if (!ParsePeView(Image.ImageBase, Image.SizeOfImage, &View))
        {
            return nullptr;
        }

        DWORD ExportRva = 0;
        DWORD ExportSize = 0;
        if (!GetExportDirectory(View, &ExportRva, &ExportSize))
        {
            return nullptr;
        }

        DWORD ExportOffset = 0;
        if (!RvaToImageOffset(View, ExportRva, &ExportOffset))
        {
            return nullptr;
        }

        const auto* ExportDirectory = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(View.Base + ExportOffset);
        DWORD NameTableOffset = 0;
        DWORD OrdinalTableOffset = 0;
        DWORD FunctionTableOffset = 0;
        if (!RvaToImageOffset(View, ExportDirectory->AddressOfNames, &NameTableOffset) ||
            !RvaToImageOffset(View, ExportDirectory->AddressOfNameOrdinals, &OrdinalTableOffset) ||
            !RvaToImageOffset(View, ExportDirectory->AddressOfFunctions, &FunctionTableOffset))
        {
            return nullptr;
        }

        const auto* NameTable = reinterpret_cast<const DWORD*>(View.Base + NameTableOffset);
        const auto* OrdinalTable = reinterpret_cast<const WORD*>(View.Base + OrdinalTableOffset);
        const auto* FunctionTable = reinterpret_cast<const DWORD*>(View.Base + FunctionTableOffset);
        const std::uint32_t TargetHash = static_cast<std::uint32_t>(FunNameHash);
        //const std::uint32_t TargetHash = HashExportName(FunName);

        for (DWORD Index = 0; Index < ExportDirectory->NumberOfNames; ++Index)
        {
            DWORD NameOffset = 0;
            if (!RvaToImageOffset(View, NameTable[Index], &NameOffset))
            {
                continue;
            }

            const char* ExportName = reinterpret_cast<const char*>(View.Base + NameOffset);
            if (HashExportName(ExportName) != TargetHash)
            {
                continue;
            }

            const WORD FunctionIndex = OrdinalTable[Index];
            const DWORD FunctionRva = FunctionTable[FunctionIndex];
            if (FunctionRva >= ExportRva && FunctionRva < ExportRva + ExportSize)
            {
                return nullptr;
            }

            DWORD FunctionOffset = 0;
            if (!RvaToImageOffset(View, FunctionRva, &FunctionOffset))
            {
                return nullptr;
            }

            return const_cast<std::uint8_t*>(View.Base) + FunctionOffset;
        }

        return nullptr;
    }

    
}
