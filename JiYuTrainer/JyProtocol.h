#pragma once
//
// JyProtocol.h - JiYu (Mythware) classroom protocol reference constants.
//
// Consolidated from the network capture analysis report (2026-12-15) and
// public community implementations. Offsets are sample-specific; verify
// against your own capture before relying on them.
//
// See docs/极域协议参考.md for the full write-up.
//

#include <windows.h>
#include <cstddef>

namespace jy {

// ---------------------------------------------------------------------------
// Ports
// ---------------------------------------------------------------------------

constexpr UINT16 kPolicyTcpPort      = 4806; // app whitelist / policy transfer
constexpr UINT16 kControlUdpPort     = 5512; // MESS / ANNO control channel
constexpr UINT16 kProbeUdpPort       = 4809; // NIPQ student probe (teacher may not listen)
constexpr UINT16 kBroadcastUdpPort   = 4988; // broadcast / remote command (LDIP, TRIP, QRIP, OONC, CANC)
constexpr UINT16 kLegacyAttackUdpPort = 4705; // community tools: JiYu 2016 command port

// ---------------------------------------------------------------------------
// FourCC magics
// ---------------------------------------------------------------------------

constexpr UINT32 MakeFourCC(char a, char b, char c, char d)
{
    return (static_cast<UINT32>(static_cast<BYTE>(a)) << 0)
         | (static_cast<UINT32>(static_cast<BYTE>(b)) << 8)
         | (static_cast<UINT32>(static_cast<BYTE>(c)) << 16)
         | (static_cast<UINT32>(static_cast<BYTE>(d)) << 24);
}

// UDP 5512
constexpr UINT32 kMagicAnno = MakeFourCC('A', 'N', 'N', 'O');
constexpr UINT32 kMagicMess = MakeFourCC('M', 'E', 'S', 'S');

// UDP 4809
constexpr UINT32 kMagicNipq = MakeFourCC('N', 'I', 'P', 'Q');

// UDP 4988
constexpr UINT32 kMagicLdip = MakeFourCC('L', 'D', 'I', 'P');
constexpr UINT32 kMagicTrip = MakeFourCC('T', 'R', 'I', 'P');
constexpr UINT32 kMagicQrip = MakeFourCC('Q', 'R', 'I', 'P');
constexpr UINT32 kMagicOonc = MakeFourCC('O', 'O', 'N', 'C');
constexpr UINT32 kMagicCanc = MakeFourCC('C', 'A', 'N', 'C');

// TCP 4806 (magics start at offset 4, after the 00 00 01 00 prefix)
constexpr UINT32 kMagicWorb = MakeFourCC('W', 'O', 'R', 'B');
constexpr UINT32 kMagicRman = MakeFourCC('R', 'M', 'A', 'N');
constexpr UINT32 kMagicCman = MakeFourCC('C', 'M', 'A', 'N');
constexpr UINT32 kMagicLifd = MakeFourCC('L', 'I', 'F', 'D');
constexpr UINT32 kMagicTrfd = MakeFourCC('T', 'R', 'F', 'D');
constexpr UINT32 kMagicBrfd = MakeFourCC('B', 'R', 'F', 'D');

// Screen / remote-control session magics (not seen in the capture)
constexpr UINT32 kMagicShco = MakeFourCC('S', 'H', 'C', 'O');
constexpr UINT32 kMagicTkpc = MakeFourCC('T', 'K', 'P', 'C');
constexpr UINT32 kMagicComd = MakeFourCC('C', 'O', 'M', 'D');
constexpr UINT32 kMagicMcmd = MakeFourCC('M', 'C', 'M', 'D');
constexpr UINT32 kMagicHhrf = MakeFourCC('H', 'H', 'R', 'F');
constexpr UINT32 kMagicHjrf = MakeFourCC('H', 'J', 'R', 'F');
constexpr UINT32 kMagicSpuc = MakeFourCC('S', 'P', 'U', 'C');

// Policy file magic
constexpr char kFppaMagic[4] = { 'F', 'P', 'P', 'A' };

// ---------------------------------------------------------------------------
// Field offsets (from the capture sample)
// ---------------------------------------------------------------------------

// TCP 4806 messages are prefixed with 00 00 01 00, so the FourCC starts at 4.
constexpr SIZE_T kTcpMagicOffset = 4;

// UDP 5512 MESS
constexpr SIZE_T kMessTargetIpOffset      = 12;
constexpr SIZE_T kMessPayloadLengthOffset = 16;
constexpr SIZE_T kMessFeatureIdOffset     = 32;

// UDP 5512 ANNO
constexpr SIZE_T kAnnoStudentIpOffset = 12;
constexpr SIZE_T kAnnoStateOffset     = 40;

// Teacher command feature ids observed in the capture.
// Only 8 (remote watch) is confirmed by public reverse engineering;
// the others are inferred from menu ordering and need UI confirmation.
constexpr UINT32 kFeatureRemoteWatch = 8;

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

inline UINT32 ReadU32LE(const BYTE* p)
{
    return (static_cast<UINT32>(p[0]) << 0)
         | (static_cast<UINT32>(p[1]) << 8)
         | (static_cast<UINT32>(p[2]) << 16)
         | (static_cast<UINT32>(p[3]) << 24);
}

inline bool HasMagicAt(const BYTE* data, SIZE_T size, SIZE_T offset, const char* magic)
{
    if (!data || !magic || size < offset + 4)
        return false;
    for (SIZE_T i = 0; i < 4; ++i)
    {
        if (static_cast<char>(data[offset + i]) != magic[i])
            return false;
    }
    return true;
}

inline bool IsFppaHeader(const BYTE* data, SIZE_T size)
{
    return HasMagicAt(data, size, 0, kFppaMagic);
}

} // namespace jy
