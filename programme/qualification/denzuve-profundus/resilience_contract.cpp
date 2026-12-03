// SPDX-License-Identifier: MIT
// Offline contract only. No node state, chain selection or consensus changes.
#include <xnuva/resilience/controller.h>
using namespace xnuva::resilience;

constexpr bool contract()
{
    Snapshot s;
    if (may_hash(decide(Intent::mine, s))) return false;
    s.connected = true;
    s.loading = false;
    s.chain_identity_valid = true;
    s.scripts_valid = true;
    s.active_tip_is_best_header = true;
    s.initial_download = false;
    s.fresh_tip = true;
    s.template_matches_current_parent = true;
    if (decide(Intent::mine, s) != Decision::mine_normal) return false;
    if (may_hash(decide(Intent::stopped, s))) return false;
    s.template_matches_current_parent = false;
    if (decide(Intent::mine, s) != Decision::refresh_work) return false;
    s.template_matches_current_parent = true;
    s.fresh_tip = false;
    if (may_hash(decide(Intent::mine, s))) return false;
    s.evidence = Evidence::corroborated;
    // Denzuve has no approved stale-tip recovery permission.
    if (decide(Intent::mine, s) != Decision::paused_recovery_policy) return false;
    s.fresh_tip = true;
    s.evidence = Evidence::conflicting;
    return !may_hash(decide(Intent::mine, s));
}
static_assert(contract());
int main() { return contract() ? 0 : 1; }
