// Numerical fidelity policy (guide v5 section 18.14): the build must not fuse a multiply and an add. The values are read through volatile
// so the compiler cannot fold them. Case: Finance_Player_OfferValueBonus's morale term at morale 100, mulss(100, 0.7f) = 70.0f then
// subss 50 = 20 in the game (probe 100, record 0x1BAD); a fused multiply-subtract keeps 69.9999988 - 50 and truncates to 19.
#include <cstdio>

int main() {
  volatile float morale = 100.0f, k = 0.7f, base = 50.0f;
  const float m = morale, a = k, b = base;
  const int term = int(m * a - b);
  // The same expression with each step stored separately, as the game's instructions do.
  volatile float product = m * a;
  const int stepwise = int(product - b);
  std::printf("morale term %d, stepwise %d (want 20)\n", term, stepwise);
  if (term != 20 || stepwise != 20) {
    std::printf("FAIL: the build contracts float multiply-add; set -ffp-contract=off (CMakeLists.txt)\n");
    return 1;
  }
  return 0;
}
