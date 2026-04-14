#pragma once
#include "nfa.h"
#include <vector>
#include <string>
#include <set>
#include <map>

struct DFAState {
    int  id;
    int  transitions[128];  // indexed by ASCII char; -1 = dead
    bool        is_accepting = false;
    std::string token_type;
    int         priority = -1;

    DFAState() : id(0), is_accepting(false), priority(-1) {
        std::fill(transitions, transitions + 128, -1);
    }
};

struct DFA {
    int                  start = 0;
    std::vector<DFAState> states;
};

class DFABuilder {
public:
    // Build a DFA from the master NFA via subset construction.
    DFA Build(NFABuilder& nfa, NFA master);

    // Minimize a DFA in place via Hopcroft's algorithm.
    DFA Minimize(const DFA& dfa);

private:
    // Subset construction helpers
    std::set<int> EpsilonClosure(NFABuilder& nfa, const std::set<int>& states);
    std::set<int> Move(NFABuilder& nfa, const std::set<int>& states, int c);

    // Determine the best (lowest-priority) accepting token for a set of NFA states.
    // Returns {"", -1} if none are accepting.
    std::pair<std::string,int> BestAccept(NFABuilder& nfa, const std::set<int>& nfa_states);
};
