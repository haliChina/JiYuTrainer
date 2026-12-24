// 协议常量与内联辅助的最小单元测试（CI 的 C++ 测试入口，见 issue #5）。
// 只依赖 JiYuTrainer/JyProtocol.h，不链接任何项目库，方便在云端快速编译运行。
#include "../JiYuTrainer/JyProtocol.h"

#include <cstdio>
#include <cstring>

static int g_failures = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);        \
            ++g_failures;                                                      \
        }                                                                      \
    } while (0)

int main()
{
    using namespace jy;

    // 端口与魔数：与 docs/极域协议参考.md 的端口/魔数表保持一致。
    static_assert(kPolicyTcpPort == 4806, "policy tcp port");
    static_assert(kControlUdpPort == 5512, "control udp port");
    static_assert(kProbeUdpPort == 4809, "probe udp port");
    static_assert(kBroadcastUdpPort == 4988, "broadcast udp port");
    static_assert(kMagicMess == 0x5353454D, "MESS FourCC");
    static_assert(kMagicAnno == 0x4F4E4E41, "ANNO FourCC");
    static_assert(kMagicTrip == 0x50495254, "TRIP FourCC");
    static_assert(kMessTargetIpOffset == 12, "MESS target ip offset");
    static_assert(kMessPayloadLengthOffset == 16, "MESS payload length offset");
    static_assert(kMessFeatureIdOffset == 32, "MESS feature id offset");
    static_assert(kAnnoStateOffset == 40, "ANNO state offset");

    BYTE mess[64] = {};
    std::memcpy(mess, "MESS", 4);
    mess[12] = 192;
    mess[13] = 168;
    mess[14] = 165;
    mess[15] = 17;
    mess[32] = 3;

    CHECK(ReadU32LE(mess) == kMagicMess);
    CHECK(mess[kMessTargetIpOffset] == 192);
    CHECK(mess[kMessTargetIpOffset + 3] == 17);
    CHECK(ReadU32LE(mess + kMessFeatureIdOffset) == 3);

    const BYTE fppa[] = { 'F', 'P', 'P', 'A', 1, 0, 0, 0 };
    CHECK(IsFppaHeader(fppa, sizeof(fppa)));
    CHECK(!IsFppaHeader(mess, sizeof(mess)));
    CHECK(!IsFppaHeader(nullptr, 0));

    if (g_failures == 0)
        std::printf("protocol_test: all checks passed\n");
    return g_failures == 0 ? 0 : 1;
}
