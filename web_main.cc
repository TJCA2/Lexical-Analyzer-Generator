// WASM entry point — compiled by Emscripten, not included in the native build.
#include <emscripten/emscripten.h>

#include "inputbuf.h"
#include "lexer.h"
#include "parser.h"
#include "nfa.h"
#include "dfa.h"
#include "scanner.h"

#include <sstream>
#include <stdexcept>
#include <string>

// Static buffer — safe because JS is single-threaded.
static std::string g_result;

extern "C" {

// run_lexer(spec, input) → token output (or an error message).
// Both arguments are null-terminated UTF-8 strings.
// The returned pointer is valid until the next call.
EMSCRIPTEN_KEEPALIVE
const char* run_lexer(const char* spec_cstr, const char* input_cstr) {
    try {
        InputBuffer    spec_buf = InputBuffer::FromString(spec_cstr);
        SpecLexer      spec_lexer(spec_buf);
        SpecParser     spec_parser(spec_lexer);
        std::vector<TokenRule> rules = spec_parser.Parse();

        NFABuilder nfa_builder;
        NFA master = nfa_builder.BuildMaster(rules);

        DFABuilder dfa_builder;
        DFA dfa = dfa_builder.Build(nfa_builder, master);
        dfa = dfa_builder.Minimize(dfa);

        InputBuffer input_buf = InputBuffer::FromString(input_cstr);
        Scanner scanner(dfa, input_buf);

        std::ostringstream out;
        while (true) {
            Token t = scanner.GetToken();
            if (t.type == "END_OF_FILE") break;
            out << t.line << ":" << t.type << " \""
                << t.lexeme << "\"\n";
        }
        g_result = out.str();
    } catch (const std::exception& e) {
        g_result = e.what();
        g_result += '\n';
    }
    return g_result.c_str();
}

} // extern "C"
