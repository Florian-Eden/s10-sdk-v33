#pragma once
#include <new>

namespace s10 {
// Keep each generated C message alive through take, callback and send.
template<class T, void (*Destroy)(T*)>
class Message {
    T* value;
public:
    explicit Message(T* ptr) : value(ptr) {
        if (!ptr) throw std::bad_alloc();
    }
    Message(const Message&) = delete;
    ~Message() { Destroy(value); }
    T* get() const { return value; }
    T* operator->() const { return value; }
};
}  // namespace s10
