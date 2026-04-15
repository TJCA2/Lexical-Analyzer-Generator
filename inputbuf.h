#pragma once
#include <istream>
#include <memory>
#include <string>
#include <vector>

class InputBuffer {
public:
    static const int END = -1;

    explicit InputBuffer(const std::string& filename);

    // Construct from an in-memory string (used by the WASM build).
    static InputBuffer FromString(const std::string& content);

    InputBuffer(InputBuffer&&) = default;
    InputBuffer& operator=(InputBuffer&&) = default;

    int  GetChar();
    void UngetChar(int c);
    bool EndOfInput();
    int  GetLineNumber() const { return line_; }

private:
    InputBuffer() = default;
    std::unique_ptr<std::istream> stream_;
    std::vector<int>              unget_stack_;
    int                           line_ = 1;
};
