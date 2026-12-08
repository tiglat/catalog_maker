#pragma once

#include <stdexcept>

// Holds an error code in Total Commander terms (E_ECREATE / E_EWRITE),
// so the caller can return it without parsing the message text.
class CatalogFileException : public std::runtime_error
{
public:
    explicit CatalogFileException(int ErrorCode, const char* pMessage)
        : std::runtime_error(pMessage), _ErrorCode(ErrorCode)
    {
    }

    int GetErrorCode() const noexcept
    {
        return _ErrorCode;
    }

private:
    const int _ErrorCode;
};
