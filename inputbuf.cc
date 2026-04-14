#include "inputbuf.h"
#include <stdexcept>

InputBuffer::InputBuffer(const std::string& filename) {
    file_.open(filename);
    if (!file_.is_open())
        throw std::runtime_error("Cannot open file: " + filename);
}

InputBuffer::~InputBuffer() {
    file_.close();
}

int InputBuffer::GetChar() {
    if (!unget_stack_.empty()) {
        int c = unget_stack_.back();
        unget_stack_.pop_back();
        if (c == '\n') line_++;
        return c;
    }
    int c = file_.get();
    if (c == std::ifstream::traits_type::eof())
        return END;
    if (c == '\n') line_++;
    return c;
}

void InputBuffer::UngetChar(int c) {
    if (c == END) return;
    if (c == '\n') line_--;
    unget_stack_.push_back(c);
}

bool InputBuffer::EndOfInput() {
    if (!unget_stack_.empty()) return false;
    int c = file_.peek();
    return c == std::ifstream::traits_type::eof();
}
