#pragma once

#include <stdexcept>
#include <string>

namespace tournament {

/// provide errors as wide text and utf-8
class Error : public std::runtime_error {
public:
    explicit Error(std::wstring message);
    const wchar_t* message() const noexcept { return message_.c_str(); }
private:
    std::wstring message_;
};

class ValidationError : public Error { public: using Error::Error; };
class StateError : public Error { public: using Error::Error; };
class NotFoundError : public Error { public: using Error::Error; };
class StorageError : public Error { public: using Error::Error; };

} // namespace tournament
