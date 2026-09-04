

#include"Utily.h"

#include <Windows.h>
#include <intrin.h>


wchar_t Utily::ToLowerWideAscii(wchar_t Value)
{
    return Value >= L'A' && Value <= L'Z'
        ? static_cast<wchar_t>(Value + (L'a' - L'A'))
        : Value;
}

uint32_t Utily::ToHash(HashValue::Module Value)
{
    return static_cast<uint32_t>(Value);
 
}

uint32_t Utily::ToHash(HashValue::Routine Value)
{
    return static_cast<uint32_t>(Value);
}

uint32_t Utily::HashAnsiString(const char* Value)
{
    // FNV-1a 32-bit。PE export 名称大小写敏感，因此这里不做大小写转换。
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



uint32_t Utily::HashWideStringIgnoreCase(const wchar_t* Value)
{
    return Value != nullptr
        ? HashWideStringIgnoreCase(Value, WideStringLength(Value))
        : 0;

}

uint32_t Utily::HashWideStringIgnoreCase(const wchar_t* Value, std::size_t CharacterCount)
{
    // FNV-1a 32-bit。模块名大小写不敏感，因此只对 ASCII 字母做大小写归一。
    constexpr std::uint32_t FnvOffsetBasis = 2166136261u;
    constexpr std::uint32_t FnvPrime = 16777619u;

    if (Value == nullptr)
    {
        return 0;
    }

    std::uint32_t Hash = FnvOffsetBasis;
    for (std::size_t Index = 0; Index < CharacterCount; ++Index)
    {
        const wchar_t LowerValue = ToLowerWideAscii(Value[Index]);
        const std::uint16_t WideValue = static_cast<std::uint16_t>(LowerValue);
        const unsigned char LowByte = static_cast<unsigned char>(WideValue & 0x00FFu);
        const unsigned char HighByte = static_cast<unsigned char>((WideValue >> 8) & 0x00FFu);

        Hash ^= LowByte;
        Hash *= FnvPrime;
        Hash ^= HighByte;
        Hash *= FnvPrime;
    }
    return Hash;
}

void* Utily::CopyMemoryRaw(void* Destination, const void* Source, std::size_t Size)
{
    auto* DestinationBytes = static_cast<unsigned char*>(Destination);
    const auto* SourceBytes = static_cast<const unsigned char*>(Source);

    while (Size-- != 0)
    {
        *DestinationBytes++ = *SourceBytes++;
    }

    return Destination;
	
}

void* Utily::SetMemoryRaw(void* Destination, int Value, std::size_t Size)
{
    auto* DestinationBytes = static_cast<unsigned char*>(Destination);
    const auto ByteValue = static_cast<unsigned char>(Value);

    while (Size-- != 0)
    {
        *DestinationBytes++ = ByteValue;
    }

    return Destination;
	
}

size_t Utily::WideStringLength(const wchar_t* Value)
{
    if (Value == nullptr)
    {
        return 0;
    }

    const wchar_t* Cursor = Value;
    while (*Cursor != L'\0')
    {
        ++Cursor;
    }

    return static_cast<size_t>(Cursor - Value);
	
}

size_t Utily::StringLength(const char* Value)
{
    if (Value == nullptr)
    {
        return 0;
    }
    const char* Cursor = Value;
    while (*Cursor != '\0')
    {
        ++Cursor;
    }
    return static_cast<size_t>(Cursor - Value);
}

bool Utily::SafeCopy(void* Destination, const void* Source, std::size_t Size)
{
    __try
    {
        CopyMemoryRaw(Destination, Source, Size);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
	
}

bool Utily::SafeReadUInt32(const void* Source, std::uint32_t* Value)
{
    if (Value == nullptr)
    {
        return false;
    }

    std::uint32_t LocalValue = 0;
    if (!SafeCopy(&LocalValue, Source, sizeof(LocalValue)))
    {
        return false;
    }

    *Value = LocalValue;
    return true;
	
}

bool Utily::SafeReadPointer(const void* Source, void** Value)
{
    if (Value == nullptr)
    {
        return false;
    }

    void* LocalValue = nullptr;
    if (!SafeCopy(&LocalValue, Source, sizeof(LocalValue)))
    {
        return false;
    }

    *Value = LocalValue;
    return true;
}

bool Utily::CopyWideText(wchar_t* Destination, uint32_t DestinationCount, const wchar_t* Source, size_t SourceLength)
{
    if (Destination == nullptr || DestinationCount == 0 || Source == nullptr)
    {
        return false;
    }

    if (SourceLength + 1 > DestinationCount)
    {
        return false;
    }

    for (std::size_t Index = 0; Index < SourceLength; ++Index)
    {
        Destination[Index] = Source[Index];
    }

    Destination[SourceLength] = L'\0';
    return true;
}




















