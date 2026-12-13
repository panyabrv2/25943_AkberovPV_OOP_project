#include "text.h"
#include "errors.h"
#include <utility>

#ifdef _WIN32
#include <windows.h>
#else
// the c++17 utf-8 converter is deprecated
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <codecvt>
#include <locale>
#endif

namespace tournament {

std::string toUtf8(const std::wstring& value) {
#ifdef _WIN32
    if (value.empty()) return {};
    const int size = static_cast<int>(value.size());
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
                                         size, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) throw ValidationError(L"не удалось преобразовать текст в UTF-8.");
    std::string result(bytes, '\0');
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), size, result.data(),
                             bytes, nullptr, nullptr)) {
        throw ValidationError(L"не удалось преобразовать текст в UTF-8.");
    }
    return result;
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(value);
#endif
}

std::wstring fromUtf8(const std::string& value) {
#ifdef _WIN32
    if (value.empty()) return {};
    const int size = static_cast<int>(value.size());
    const int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), size, nullptr, 0);
    if (chars <= 0) throw ValidationError(L"неверный текст UTF-8.");
    std::wstring result(chars, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), size, result.data(), chars)) {
        throw ValidationError(L"неверный текст UTF-8.");
    }
    return result;
#else
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    try {
        auto result = converter.from_bytes(value);
        if (converter.converted() == value.size()) return result;
    } catch (const std::range_error&) {
        throw ValidationError(L"неверный текст UTF-8.");
    }
    throw ValidationError(L"неполная последовательность UTF-8.");
#endif
}

Error::Error(std::wstring message)
    : std::runtime_error(toUtf8(message)), message_(std::move(message)) {}

} // namespace tournament
