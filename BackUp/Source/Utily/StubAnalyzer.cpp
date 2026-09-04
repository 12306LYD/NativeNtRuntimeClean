

#include"StubAnalyzer.h"

#include <set>
#include <capstone/capstone.h>


int Stub::GetFunctioonSize(const void* Address)
{
    constexpr std::size_t MaxScanSize = 512;

    if (Address == nullptr)
    {
        return 0;
    }

    csh Handle = 0;
#if defined(_M_X64)
    const cs_mode Mode = CS_MODE_64;
#elif defined(_M_IX86)
    const cs_mode Mode = CS_MODE_32;
#else
    const cs_mode Mode = CS_MODE_64;
#endif
    if (cs_open(CS_ARCH_X86, Mode, &Handle) != CS_ERR_OK)
    {
        return 0;
    }

    cs_option(Handle, CS_OPT_DETAIL, CS_OPT_ON);

    cs_insn* Insn = cs_malloc(Handle);
    if (Insn == nullptr)
    {
        cs_close(&Handle);
        return 0;
    }

    const std::uint64_t BaseAddress = reinterpret_cast<std::uint64_t>(Address);
    const std::uint64_t MaxEndAddress = BaseAddress + MaxScanSize;
    std::uint64_t RequiredEndAddress = BaseAddress;
    std::set<std::uint64_t> DecodeQueue;
    std::set<std::uint64_t> DecodedAddresses;
    DecodeQueue.insert(BaseAddress);

    while (!DecodeQueue.empty() && DecodedAddresses.size() < 256)
    {
        std::uint64_t CurrentAddress = *DecodeQueue.begin();
        DecodeQueue.erase(DecodeQueue.begin());

        while (CurrentAddress >= BaseAddress &&
            CurrentAddress < MaxEndAddress &&
            DecodedAddresses.find(CurrentAddress) == DecodedAddresses.end())
        {
            const std::size_t Offset = static_cast<std::size_t>(CurrentAddress - BaseAddress);
            const std::uint8_t* Cursor = static_cast<const std::uint8_t*>(Address) + Offset;
            std::size_t Size = MaxScanSize - Offset;
            std::uint64_t AddressCursor = CurrentAddress;
            if (!cs_disasm_iter(Handle, &Cursor, &Size, &AddressCursor, Insn))
            {
                cs_free(Insn, 1);
                cs_close(&Handle);
                return 0;
            }

            DecodedAddresses.insert(Insn->address);

            if (AddressCursor > RequiredEndAddress)
            {
                RequiredEndAddress = AddressCursor;
            }

            if (cs_insn_group(Handle, Insn, CS_GRP_JUMP) ||
                cs_insn_group(Handle, Insn, CS_GRP_CALL))
            {
                if (Insn->detail != nullptr)
                {
                    const cs_x86& X86 = Insn->detail->x86;
                    for (std::uint8_t Index = 0; Index < X86.op_count; ++Index)
                    {
                        if (X86.operands[Index].type != X86_OP_IMM)
                        {
                            continue;
                        }

                        const std::uint64_t Target = static_cast<std::uint64_t>(X86.operands[Index].imm);
                        if (Target >= BaseAddress && Target < MaxEndAddress)
                        {
                            DecodeQueue.insert(Target);
                        }
                        break;
                    }
                }

                if (Insn->id == X86_INS_JMP)
                {
                    break;
                }
            }

            if (cs_insn_group(Handle, Insn, CS_GRP_RET))
            {
                break;
            }

            CurrentAddress = AddressCursor;
        }
    }

    cs_free(Insn, 1);
    cs_close(&Handle);

    if (DecodedAddresses.empty() || RequiredEndAddress <= BaseAddress)
    {
        return 0;
    }

    return static_cast<std::uint32_t>(RequiredEndAddress - BaseAddress);

}
