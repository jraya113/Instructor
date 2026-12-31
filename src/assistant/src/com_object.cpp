#include "com_object.hpp"

#include <algorithm>
#include <vector>

namespace instructor::assistant {

namespace {

std::wstring Wide(const std::string& text) {
    std::wstring wide(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), static_cast<int>(wide.size()));
    return wide;
}

std::string Utf8(const wchar_t* text, int size) {
    std::string utf8(static_cast<std::size_t>(WideCharToMultiByte(CP_UTF8, 0, text, size, nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, size, utf8.data(), static_cast<int>(utf8.size()), nullptr, nullptr);
    return utf8;
}

std::string Utf8(BSTR text) {
    return text ? Utf8(text, static_cast<int>(SysStringLen(text))) : std::string();
}

BSTR NewText(const std::wstring& text) {
    return SysAllocStringLen(text.data(), static_cast<UINT>(text.size()));
}

/// The texts in it are ours to free.
std::string TakeText(EXCEPINFO& problem) {
    const std::string text = Utf8(problem.bstrDescription);
    SysFreeString(problem.bstrSource);
    SysFreeString(problem.bstrDescription);
    SysFreeString(problem.bstrHelpFile);
    return text;
}

} // namespace

bool ComError::IsBusy() const noexcept {
    return code_ == RPC_E_CALL_REJECTED || code_ == RPC_E_SERVERCALL_RETRYLATER;
}

ComValue::ComValue(const std::string& text) : ComValue() {
    value_.vt = VT_BSTR;
    value_.bstrVal = NewText(Wide(text));
}

ComValue::ComValue(const std::filesystem::path& path) : ComValue() {
    value_.vt = VT_BSTR;
    value_.bstrVal = NewText(path.wstring());
}

ComValue::ComValue(long number) : ComValue() {
    value_.vt = VT_I4;
    value_.lVal = number;
}

ComValue::ComValue(bool yes) : ComValue() {
    value_.vt = VT_BOOL;
    value_.boolVal = yes ? VARIANT_TRUE : VARIANT_FALSE;
}

ComValue::ComValue(const ComValue& other) : ComValue() {
    VariantCopy(&value_, const_cast<VARIANT*>(&other.value_));
}

ComValue ComValue::Running(const wchar_t* program) {
    ComValue out;
    CLSID id{};
    IUnknown* object = nullptr;
    if (FAILED(CLSIDFromProgID(program, &id)) || FAILED(GetActiveObject(id, nullptr, &object)) || !object) {
        return out;
    }
    IDispatch* dispatch = nullptr;
    if (SUCCEEDED(object->QueryInterface(IID_IDispatch, reinterpret_cast<void**>(&dispatch))) && dispatch) {
        out.value_.vt = VT_DISPATCH;
        out.value_.pdispVal = dispatch;
    }
    object->Release();
    return out;
}

std::string ComValue::Text() const {
    return value_.vt == VT_BSTR ? Utf8(value_.bstrVal) : std::string();
}

long ComValue::Number() const {
    VARIANT number;
    VariantInit(&number);
    return SUCCEEDED(VariantChangeType(&number, const_cast<VARIANT*>(&value_), 0, VT_I4)) ? number.lVal : 0;
}

bool ComValue::IsTrue() const {
    return Number() != 0;
}

ComValue ComValue::Invoke(const wchar_t* name, int kind, std::initializer_list<ComValue> arguments) const {
    const auto label = Utf8(name, static_cast<int>(wcslen(name)));
    if (!IsObject()) {
        throw ComError(label + " is not available", E_POINTER);
    }
    auto* wanted = const_cast<wchar_t*>(name); // Only read, but declared without const
    DISPID id = 0;
    if (const auto code = value_.pdispVal->GetIDsOfNames(IID_NULL, &wanted, 1, LOCALE_USER_DEFAULT, &id); FAILED(code)) {
        throw ComError(label + " is not known", code);
    }
    std::vector<VARIANT> reversed; // COM wants the last argument first. The values stay with `arguments`.
    std::ranges::transform(arguments, std::back_inserter(reversed), &ComValue::value_);
    std::ranges::reverse(reversed);
    DISPID put = DISPID_PROPERTYPUT;
    DISPPARAMS parameters{reversed.data(), nullptr, static_cast<UINT>(reversed.size()), 0};
    if (kind == DISPATCH_PROPERTYPUT) {
        parameters.rgdispidNamedArgs = &put;
        parameters.cNamedArgs = 1;
    }
    ComValue result;
    EXCEPINFO problem{};
    const auto code = value_.pdispVal->Invoke(id, IID_NULL, LOCALE_USER_DEFAULT, static_cast<WORD>(kind), &parameters,
                                             kind == DISPATCH_PROPERTYPUT ? nullptr : &result.value_, &problem, nullptr);
    const auto text = TakeText(problem);
    if (FAILED(code)) {
        throw ComError(label + " failed" + (text.empty() ? std::string() : ": " + text), code);
    }
    return result;
}

} // namespace instructor::assistant
