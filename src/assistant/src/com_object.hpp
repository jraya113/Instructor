#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <objbase.h>
#include <oleauto.h>

#include <filesystem>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>

// Talks to programs that let others control them through COM Automation, by the names of their functions. So Spark Assembler
// needs no file of theirs to be built, and works with several versions of them.
namespace instructor::assistant {

/// What a program answered to a call that failed
class ComError : public std::runtime_error {
public:
    ComError(const std::string& text, HRESULT code) : std::runtime_error(text), code_(code) {}
    [[nodiscard]] HRESULT Code() const noexcept { return code_; }
    /// Whether the program waits for its user, for example in a dialog
    [[nodiscard]] bool IsBusy() const noexcept;

private:
    HRESULT code_;
};

/// Prepares this thread for COM as long as it exists. Every ComValue has to be gone before.
class ComThread {
public:
    ComThread() : isReady_(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {}
    ~ComThread() {
        if (isReady_) {
            CoUninitialize();
        }
    }
    ComThread(const ComThread&) = delete;
    ComThread& operator=(const ComThread&) = delete;

private:
    bool isReady_;
};

/// A value or an object of another program
class ComValue {
public:
    ComValue() { VariantInit(&value_); }
    ComValue(const std::string& text);
    ComValue(const std::filesystem::path& path);
    ComValue(long number);
    ComValue(bool yes);
    ComValue(const ComValue& other);
    ComValue(ComValue&& other) noexcept : value_(other.value_) { VariantInit(&other.value_); }
    ComValue& operator=(ComValue other) noexcept {
        std::swap(value_, other.value_);
        return *this;
    }
    ~ComValue() { VariantClear(&value_); }

    /// The program that is running under this name, such as "Inventor.Application". IsObject is false when there is none.
    [[nodiscard]] static ComValue Running(const wchar_t* program);

    [[nodiscard]] bool IsObject() const noexcept { return value_.vt == VT_DISPATCH && value_.pdispVal; }
    [[nodiscard]] std::string Text() const; // Empty when it is no text
    [[nodiscard]] long Number() const;      // 0 when it is no number
    [[nodiscard]] bool IsTrue() const;

    // These throw ComError when the program refuses.
    [[nodiscard]] ComValue Get(const wchar_t* name) const { return Invoke(name, DISPATCH_PROPERTYGET, {}); }
    ComValue Call(const wchar_t* name, std::initializer_list<ComValue> arguments = {}) const { return Invoke(name, DISPATCH_METHOD | DISPATCH_PROPERTYGET, arguments); }
    void Set(const wchar_t* name, const ComValue& value) const { Invoke(name, DISPATCH_PROPERTYPUT, {value}); }
    /// For a property that has an argument, such as an entry of a list
    void SetAt(const wchar_t* name, const ComValue& key, const ComValue& value) const { Invoke(name, DISPATCH_PROPERTYPUT, {key, value}); }

private:
    ComValue Invoke(const wchar_t* name, int kind, std::initializer_list<ComValue> arguments) const;

    VARIANT value_;
};

} // namespace instructor::assistant
