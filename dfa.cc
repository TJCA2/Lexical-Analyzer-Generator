#include "dfa.h"
#include <algorithm>
#include <queue>
#include <unordered_map>
#include <functional>
#include <cassert>

// ── helpers ───────────────────────────────────────────────────────────────────

std::set<int> DFABuilder::EpsilonClosure(NFABuilder& nfa,
                                          const std::set<int>& states) {
    std::set<int>   closure = states;
    std::queue<int> worklist;
    for (int s : states) worklist.push(s);

    while (!worklist.empty()) {
        int cur = worklist.front(); worklist.pop();
        for (int next : nfa.State(cur).epsilon) {
            if (!closure.count(next)) {
                closure.insert(next);
                worklist.push(next);
            }
        }
    }
    return closure;
}

std::set<int> DFABuilder::Move(NFABuilder& nfa,
                                const std::set<int>& states, int c) {
    std::set<int> result;
    for (int s : states) {
        auto it = nfa.State(s).transitions.find(c);
        if (it != nfa.State(s).transitions.end())
            for (int next : it->second)
                result.insert(next);
    }
    return result;
}

std::pair<std::string,int> DFABuilder::BestAccept(NFABuilder& nfa,
                                                    const std::set<int>& nfa_states) {
    std::string best_type;
    int         best_pri = -1;
    for (int s : nfa_states) {
        const NFAState& ns = nfa.State(s);
        if (ns.is_accepting) {
            if (best_pri == -1 || ns.priority < best_pri) {
                best_pri  = ns.priority;
                best_type = ns.token_type;
            }
        }
    }
    return {best_type, best_pri};
}

// ── subset construction ───────────────────────────────────────────────────────

DFA DFABuilder::Build(NFABuilder& nfa, NFA master) {
    DFA dfa;

    // Map from NFA state-set → DFA state ID
    std::map<std::set<int>, int> state_map;

    std::set<int> start_set = EpsilonClosure(nfa, {master.start});
    int start_id = 0;
    state_map[start_set] = start_id;

    dfa.states.emplace_back();
    dfa.states[0].id = 0;
    auto [tok, pri] = BestAccept(nfa, start_set);
    if (pri != -1) {
        dfa.states[0].is_accepting = true;
        dfa.states[0].token_type   = tok;
        dfa.states[0].priority     = pri;
    }
    dfa.start = 0;

    std::queue<std::pair<std::set<int>, int>> worklist;
    worklist.push({start_set, start_id});

    while (!worklist.empty()) {
        auto [cur_set, cur_id] = worklist.front();
        worklist.pop();

        for (int c = 0; c < 128; ++c) {
            std::set<int> moved   = Move(nfa, cur_set, c);
            if (moved.empty()) continue;
            std::set<int> closure = EpsilonClosure(nfa, moved);
            if (closure.empty()) continue;

            int next_id;
            auto it = state_map.find(closure);
            if (it == state_map.end()) {
                next_id = (int)dfa.states.size();
                state_map[closure] = next_id;

                DFAState ds;
                ds.id = next_id;
                auto [t, p] = BestAccept(nfa, closure);
                if (p != -1) {
                    ds.is_accepting = true;
                    ds.token_type   = t;
                    ds.priority     = p;
                }
                dfa.states.push_back(ds);
                worklist.push({closure, next_id});
            } else {
                next_id = it->second;
            }
            dfa.states[cur_id].transitions[c] = next_id;
        }
    }
    return dfa;
}

// ── Hopcroft's minimization ───────────────────────────────────────────────────

DFA DFABuilder::Minimize(const DFA& dfa) {
    const int N = (int)dfa.states.size();
    if (N == 0) return dfa;

    // Partition states into groups.
    // Initial groups:
    //   - one group per distinct (token_type, priority) for accepting states
    //   - one group for all non-accepting states
    //   - one virtual "dead" group (represented by index -1 in transitions)

    // group_of[state_id] = group index
    std::vector<int> group_of(N);
    std::map<std::pair<std::string,int>, int> accept_groups;
    int non_accept_group = 0;
    int next_group = 1;

    // Assign non-accepting states to group 0.
    for (int i = 0; i < N; ++i) {
        if (dfa.states[i].is_accepting) {
            auto key = std::make_pair(dfa.states[i].token_type, dfa.states[i].priority);
            auto it  = accept_groups.find(key);
            if (it == accept_groups.end()) {
                accept_groups[key] = next_group;
                group_of[i]        = next_group++;
            } else {
                group_of[i] = it->second;
            }
        } else {
            group_of[i] = non_accept_group;
        }
    }

    int num_groups = next_group;

    // Use -1 as the sentinel for "dead/no transition" in signatures.
    // Group IDs are always >= 0, so -1 can never collide with a real group.
    auto get_group = [&](int state_id) -> int {
        if (state_id == -1) return -1;
        return group_of[state_id];
    };

    // Iteratively refine partitions.
    // Each iteration rebuilds the group membership list and looks for one split.
    // When a split is found we restart immediately (changed=true, break).
    bool changed = true;
    while (changed) {
        changed = false;

        // Collect members per group using the snapshot of num_groups at this iteration.
        int cur_num_groups = num_groups;
        std::vector<std::vector<int>> groups(cur_num_groups);
        for (int i = 0; i < N; ++i)
            groups[group_of[i]].push_back(i);

        for (int g = 0; g < cur_num_groups && !changed; ++g) {
            if (groups[g].size() <= 1) continue;

            // Compute the transition signature for each member of group g.
            // Signature: for each ASCII char, the group the transition leads to.
            // Group all members by their signature; any group with >1 distinct
            // signature needs splitting.
            std::map<std::vector<int>, int> sig_to_group;

            // The first member keeps group g.
            {
                int s = groups[g][0];
                std::vector<int> sig(128);
                for (int c = 0; c < 128; ++c)
                    sig[c] = get_group(dfa.states[s].transitions[c]);
                sig_to_group[sig] = g;
            }

            for (int i = 1; i < (int)groups[g].size(); ++i) {
                int s = groups[g][i];
                std::vector<int> sig(128);
                for (int c = 0; c < 128; ++c)
                    sig[c] = get_group(dfa.states[s].transitions[c]);

                auto it = sig_to_group.find(sig);
                if (it == sig_to_group.end()) {
                    // New signature → new group.
                    sig_to_group[sig] = num_groups++;
                    group_of[s] = sig_to_group[sig];
                    changed = true;
                } else {
                    group_of[s] = it->second;
                }
            }
        }
    }

    // Build minimized DFA.
    // One state per group. Representative = first member encountered.
    std::vector<int> rep(num_groups, -1);
    for (int i = 0; i < N; ++i)
        if (rep[group_of[i]] == -1)
            rep[group_of[i]] = i;

    DFA min_dfa;
    min_dfa.states.resize(num_groups);

    for (int g = 0; g < num_groups; ++g) {
        int r = rep[g];
        DFAState& ds = min_dfa.states[g];
        ds.id = g;
        if (r == -1) continue; // unused group

        const DFAState& orig = dfa.states[r];
        ds.is_accepting = orig.is_accepting;
        ds.token_type   = orig.token_type;
        ds.priority     = orig.priority;

        for (int c = 0; c < 128; ++c) {
            int dest = orig.transitions[c];
            ds.transitions[c] = (dest == -1) ? -1 : group_of[dest];
        }
    }

    min_dfa.start = group_of[dfa.start];

    // Remove unreachable states (groups with no representative).
    // Compact group IDs.
    std::vector<int> old_to_new(num_groups, -1);
    std::vector<DFAState> compact;
    for (int g = 0; g < num_groups; ++g) {
        if (rep[g] == -1) continue;
        old_to_new[g] = (int)compact.size();
        compact.push_back(min_dfa.states[g]);
    }
    // Remap transitions and IDs.
    for (DFAState& ds : compact) {
        ds.id = old_to_new[ds.id];
        for (int c = 0; c < 128; ++c) {
            int d = ds.transitions[c];
            ds.transitions[c] = (d == -1 || old_to_new[d] == -1) ? -1 : old_to_new[d];
        }
    }
    min_dfa.states = compact;
    min_dfa.start  = old_to_new[min_dfa.start];

    return min_dfa;
}
