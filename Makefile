CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -O2

TARGET  := lexer
SRCS    := main.cc inputbuf.cc lexer.cc parser.cc nfa.cc dfa.cc scanner.cc
OBJS    := $(SRCS:.cc=.o)

# WebAssembly build (requires Emscripten: https://emscripten.org)
WASM_SRCS  := web_main.cc inputbuf.cc lexer.cc parser.cc nfa.cc dfa.cc scanner.cc
WASM_FLAGS := -O2 -std=c++17 -fexceptions \
              -s WASM=1 \
              -s MODULARIZE=1 \
              -s EXPORT_NAME='"LexerModule"' \
              -s EXPORTED_FUNCTIONS='["_run_lexer"]' \
              -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap"]' \
              -s ALLOW_MEMORY_GROWTH=1

.PHONY: all clean test asan wasm

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cc
	$(CXX) $(CXXFLAGS) -c -o $@ $<

# Header dependencies
main.o:     main.cc inputbuf.h lexer.h parser.h nfa.h dfa.h scanner.h
inputbuf.o: inputbuf.cc inputbuf.h
lexer.o:    lexer.cc lexer.h inputbuf.h
parser.o:   parser.cc parser.h lexer.h
nfa.o:      nfa.cc nfa.h parser.h
dfa.o:      dfa.cc dfa.h nfa.h
scanner.o:  scanner.cc scanner.h dfa.h inputbuf.h

wasm: $(WASM_SRCS)
	@mkdir -p docs
	em++ $(WASM_FLAGS) -o docs/lexer.js $(WASM_SRCS)

clean:
	rm -f $(OBJS) $(TARGET)

# Build with AddressSanitizer + UBSan for debugging
asan: CXXFLAGS += -fsanitize=address,undefined -g -O1
asan: clean $(TARGET)

# Run all tests in tests/ directory (expects tests/NAME.lex + tests/NAME.txt + tests/NAME.expected)
test: $(TARGET)
	@bash -c '\
	pass=0; fail=0; \
	for lex in tests/*.lex; do \
	    base=$$(basename $$lex .lex); \
	    txt=tests/$$base.txt; \
	    expected=tests/$$base.expected; \
	    if [ ! -f "$$txt" ] || [ ! -f "$$expected" ]; then continue; fi; \
	    actual=$$(./$(TARGET) $$lex $$txt 2>&1); \
	    if diff -q <(printf "%s\n" "$$actual") $$expected > /dev/null 2>&1; then \
	        echo "PASS: $$base"; pass=$$((pass+1)); \
	    else \
	        echo "FAIL: $$base"; \
	        diff <(printf "%s\n" "$$actual") $$expected; \
	        fail=$$((fail+1)); \
	    fi; \
	done; \
	echo ""; \
	echo "Results: $$pass passed, $$fail failed"'
