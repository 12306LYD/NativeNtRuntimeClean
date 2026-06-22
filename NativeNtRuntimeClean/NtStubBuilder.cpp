#include "NtStubBuilder.h"

#include "Utils.h"

// NtStubBuilder 只负责“从 ntdll 入口提取 syscall 信息并生成私有 stub”。
// 它不负责查找模块、不负责分配内存、不负责修改页面保护。
namespace NativeNt::Internal
{
    namespace
    {
        // 某些导出入口可能先跳到实际 stub，这里跟随常见短跳/近跳/间接跳转。
        const std::uint8_t* FollowRelativeJump32(const std::uint8_t* Address)
        {
            const auto Offset = *reinterpret_cast<const std::int32_t*>(Address + 1);
            return Address + 5 + Offset;
        }

        const std::uint8_t* FollowRelativeJump8(const std::uint8_t* Address)
        {
            const auto Offset = *reinterpret_cast<const std::int8_t*>(Address + 1);
            return Address + 2 + Offset;
        }

        const std::uint8_t* FollowForwarderJumps(const std::uint8_t* Entry)
        {
            const std::uint8_t* Cursor = Entry;
            if (Cursor == nullptr)
            {
                return nullptr;
            }

            for (std::uint32_t Count = 0; Count < 8; ++Count)
            {
                if (Cursor[0] == 0xE9)
                {
                    Cursor = FollowRelativeJump32(Cursor);
                    continue;
                }

                if (Cursor[0] == 0xEB)
                {
                    Cursor = FollowRelativeJump8(Cursor);
                    continue;
                }

#if defined(_M_X64)
                if (Cursor[0] == 0xFF && Cursor[1] == 0x25)
                {
                    const auto Offset = *reinterpret_cast<const std::int32_t*>(Cursor + 2);
                    const auto Slot = reinterpret_cast<const std::uint8_t* const*>(Cursor + 6 + Offset);
                    Cursor = *Slot;
                    continue;
                }
#elif defined(_M_IX86)
                if (Cursor[0] == 0xFF && Cursor[1] == 0x25)
                {
                    const auto Slot = *reinterpret_cast<const std::uint8_t* const* const*>(Cursor + 2);
                    Cursor = *Slot;
                    continue;
                }
#endif

                break;
            }

            return Cursor;
        }

#if defined(_M_X64)
        bool ExtractSyscallIdX64(const std::uint8_t* Entry, std::uint32_t* SyscallId)
        {
            if (SyscallId == nullptr)
            {
                return false;
            }

            const std::uint8_t* Cursor = FollowForwarderJumps(Entry);
            if (Cursor == nullptr)
            {
                return false;
            }

            // x64 常见 Nt stub 形态：
            // mov r10, rcx; mov eax, syscall_id; syscall; ret
            if (Cursor[0] != 0x4C || Cursor[1] != 0x8B || Cursor[2] != 0xD1 || Cursor[3] != 0xB8)
            {
                return false;
            }

            for (std::uint32_t Offset = 8; Offset < 32; ++Offset)
            {
                if (Cursor[Offset] == 0x0F && Cursor[Offset + 1] == 0x05 && Cursor[Offset + 2] == 0xC3)
                {
                    std::uint32_t LocalSyscallId = 0;
                    CopyMemoryRaw(&LocalSyscallId, Cursor + 4, sizeof(LocalSyscallId));
                    *SyscallId = LocalSyscallId;
                    return true;
                }
            }

            return false;
        }

        StubBuildResult BuildX64Stub(void* Destination, const std::uint8_t* Entry)
        {
            std::uint32_t SyscallId = 0;
            if (!ExtractSyscallIdX64(Entry, &SyscallId))
            {
                return { false, 0 };
            }

            std::uint8_t Stub[] =
            {
                0x4C, 0x8B, 0xD1,
                0xB8, 0, 0, 0, 0,
                0x0F, 0x05,
                0xC3
            };

            CopyMemoryRaw(Stub + 4, &SyscallId, sizeof(SyscallId));
            CopyMemoryRaw(Destination, Stub, sizeof(Stub));
            return { true, sizeof(Stub) };
        }
#elif defined(_M_IX86)
        struct X86StubInfo
        {
            std::uint32_t SyscallId;
            std::uint32_t CallTarget;
            bool HasRetImm;
            std::uint16_t RetImm;
        };

        bool IsX86Return(const std::uint8_t* Address, std::size_t* ReturnSize)
        {
            if (ReturnSize == nullptr)
            {
                return false;
            }

            if (Address[0] == 0xC3)
            {
                *ReturnSize = 1;
                return true;
            }

            if (Address[0] == 0xC2)
            {
                *ReturnSize = 3;
                return true;
            }

            return false;
        }

        bool ExtractX86StubInfo(const std::uint8_t* Entry, X86StubInfo* Info)
        {
            if (Info == nullptr)
            {
                return false;
            }

            // x86 Nt stub 形态和系统版本相关，这里提取 syscall id、调用目标和 ret imm。
            const std::uint8_t* Cursor = FollowForwarderJumps(Entry);
            if (Cursor == nullptr || Cursor[0] != 0xB8)
            {
                return false;
            }

            X86StubInfo LocalInfo = {};
            CopyMemoryRaw(&LocalInfo.SyscallId, Cursor + 1, sizeof(LocalInfo.SyscallId));

            for (std::uint32_t Offset = 5; Offset < 48; ++Offset)
            {
                if (Cursor[Offset] == 0xBA && Cursor[Offset + 5] == 0xFF && Cursor[Offset + 6] == 0xD2)
                {
                    CopyMemoryRaw(&LocalInfo.CallTarget, Cursor + Offset + 1, sizeof(LocalInfo.CallTarget));
                }

                if (Cursor[Offset] == 0xE8)
                {
                    std::int32_t Relative = 0;
                    CopyMemoryRaw(&Relative, Cursor + Offset + 1, sizeof(Relative));
                    LocalInfo.CallTarget = reinterpret_cast<std::uint32_t>(Cursor + Offset + 5 + Relative);
                }

                if (Cursor[Offset] == 0xC3)
                {
                    LocalInfo.HasRetImm = false;
                    LocalInfo.RetImm = 0;
                    *Info = LocalInfo;
                    return LocalInfo.CallTarget != 0;
                }

                if (Cursor[Offset] == 0xC2)
                {
                    LocalInfo.HasRetImm = true;
                    CopyMemoryRaw(&LocalInfo.RetImm, Cursor + Offset + 1, sizeof(LocalInfo.RetImm));
                    *Info = LocalInfo;
                    return LocalInfo.CallTarget != 0;
                }
            }

            return false;
        }

        StubBuildResult BuildX86Stub(void* Destination, const std::uint8_t* Entry)
        {
            X86StubInfo Info = {};
            if (!ExtractX86StubInfo(Entry, &Info))
            {
                return { false, 0 };
            }

            auto* Stub = static_cast<std::uint8_t*>(Destination);
            std::size_t Offset = 0;

            Stub[Offset++] = 0xB8;
            CopyMemoryRaw(Stub + Offset, &Info.SyscallId, sizeof(Info.SyscallId));
            Offset += sizeof(Info.SyscallId);

            Stub[Offset++] = 0xBA;
            CopyMemoryRaw(Stub + Offset, &Info.CallTarget, sizeof(Info.CallTarget));
            Offset += sizeof(Info.CallTarget);

            Stub[Offset++] = 0xFF;
            Stub[Offset++] = 0xD2;

            if (Info.HasRetImm)
            {
                Stub[Offset++] = 0xC2;
                CopyMemoryRaw(Stub + Offset, &Info.RetImm, sizeof(Info.RetImm));
                Offset += sizeof(Info.RetImm);
            }
            else
            {
                Stub[Offset++] = 0xC3;
            }

            return { true, Offset };
        }

        StubBuildResult CopyX86Stub(void* Destination, const std::uint8_t* Entry)
        {
            // 兜底路径：如果无法稳定拆出 x86 stub 信息，就复制到 ret 为止的原始 stub。
            const std::uint8_t* Cursor = FollowForwarderJumps(Entry);
            if (Cursor == nullptr)
            {
                return { false, 0 };
            }

            std::size_t Size = 0;
            while (Size + 3 < PrivateStubSize)
            {
                std::size_t ReturnSize = 0;
                if (IsX86Return(Cursor + Size, &ReturnSize))
                {
                    Size += ReturnSize;
                    CopyMemoryRaw(Destination, Cursor, Size);
                    return { true, Size };
                }

                ++Size;
            }

            return { false, 0 };
        }
#endif
    }

    StubBuildResult BuildPrivateNtStub(void* Destination, const void* NtdllEntry)
    {
        if (Destination == nullptr || NtdllEntry == nullptr)
        {
            return { false, 0 };
        }

#if defined(_M_X64)
        return BuildX64Stub(Destination, static_cast<const std::uint8_t*>(NtdllEntry));
#elif defined(_M_IX86)
        StubBuildResult Result = BuildX86Stub(Destination, static_cast<const std::uint8_t*>(NtdllEntry));
        return Result.Succeeded ? Result : CopyX86Stub(Destination, static_cast<const std::uint8_t*>(NtdllEntry));
#else
        return { false, 0 };
#endif
    }
}
