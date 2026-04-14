#pragma once
#include "parser.h"
#include <string>
#include <vector>
#include <unordered_map>

// A single NFA state in the global flat pool.
struct NFAState {
    int id;
    std::unordered_map<int, std::vector<int>> transitions; // char value → target IDs
    std::vector<int> epsilon;
    bool        is_accepting = false;
    std::string token_type;  // set only on accept states
    int         priority = -1;
};

// A Thompson fragment: just the IDs of its start and (single) accept state.
struct NFA {
    int start;
    int accept;
};

class NFABuilder {
public:
    // Create states and build fragments via Thompson's construction.
    NFA BuildFromRegex(const std::string& regex,
                       const std::string& token_type,
                       int                priority);

    // Combine all per-token NFAs into one master NFA via a new shared start state.
    NFA BuildMaster(const std::vector<TokenRule>& rules);

    // Access the global state pool (used by DFABuilder).
    const std::vector<NFAState>& States() const { return states_; }
    NFAState& State(int id) { return states_[id]; }

private:
    std::vector<NFAState> states_;

    int NewState();

    // Thompson primitives
    NFA BuildChar(int c);
    NFA BuildEpsilon();
    NFA BuildConcat(NFA n1, NFA n2);
    NFA BuildUnion(NFA n1, NFA n2);
    NFA BuildStar(NFA n);
    NFA BuildPlus(NFA n);
    NFA BuildOptional(NFA n);
    NFA BuildCharSet(const std::vector<int>& chars);

    // Recursive-descent regex parser
    NFA ParseRegex(const std::string& s, size_t& pos);
    NFA ParseConcat(const std::string& s, size_t& pos);
    NFA ParseRepeat(const std::string& s, size_t& pos);
    NFA ParseAtom(const std::string& s, size_t& pos);
    NFA ParseCharClass(const std::string& s, size_t& pos);
    int  ParseEscape(const std::string& s, size_t& pos);

    [[noreturn]] static void RegexError(const std::string& msg, const std::string& regex, size_t pos);
};
