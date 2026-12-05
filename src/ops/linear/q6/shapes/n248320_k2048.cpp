#include "ops/linear/q6/q6_shapes.h"

#include "ops/common/device_route.h"

#include <array>

namespace ninfer::ops::detail {

Q6Launch select_q6_n248320_k2048(std::int32_t tokens) {
    if (tokens <= 3) return launch_q6_a16_simt_r8_t4_cg;
    if (tokens <= 16) return launch_q6_a16_mma_r64_t16_k128;
    if (tokens <= 24) return launch_q6_a16_mma_r64_t24_k128;
    if (tokens <= 32) return launch_q6_a16_mma_r64_t32_k128;
    if (tokens <= 40) return launch_q6_a16_mma_r64_t40_k128;
    if (tokens <= 48) return launch_q6_a16_mma_r64_t48_k128;
    if (tokens <= 56) return launch_q6_a16_mma_r64_t56_k128;
    if (tokens <= 64) return launch_q6_a16_mma_r64_t64_k128;
    if (tokens <= 72) return launch_q6_a16_mma_r64_t72_k128;
    if (tokens <= 80) return launch_q6_a16_mma_r64_t80;
    if (tokens <= 96) return launch_q6_a16_mma_r64_t96;
    if (tokens <= 112) return launch_q6_a16_mma_r64_t112;
    return launch_q6_a16_mma_r64_t128;
}

Q6Launch routed_q6_n248320_k2048(std::int32_t tokens) {
    enum class Head : std::uint8_t { Gemv, SmallT };
    static constexpr std::array<DeviceRouteCandidate<Head>, 2> kCandidates{{
        {"gemv", Head::Gemv, 2},
        {"small_t", Head::SmallT, 32},
    }};
    const auto* routed = routed_candidate<Head>("q6_head/248320x2048", tokens, kCandidates);
    if (routed == nullptr) { return nullptr; }
    if (routed->id == Head::Gemv) {
        return tokens == 1 ? launch_q6_a16_rowsplit_gemv_t1 : launch_q6_a16_rowsplit_gemv_t2;
    }
    if (tokens <= 8) { return launch_q6_a16_small_t_c8; }
    if (tokens <= 16) { return launch_q6_a16_small_t_c16; }
    return launch_q6_a16_small_t_c32;
}

} // namespace ninfer::ops::detail
