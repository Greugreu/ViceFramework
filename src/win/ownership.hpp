// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "store.hpp"
namespace vf::win {
// Every loaded copy, including a renamed DLL, shares one registration owner.
// The object exists for the process only. Neither adapter waits on a lock.
class Owner {
    HANDLE marker_ = nullptr;

  public:
    Owner() = default;
    Owner(const Owner&) = delete;
    Owner& operator=(const Owner&) = delete;
    bool claim() noexcept {
        if (marker_) return false;
        wchar_t name[96]{};
        swprintf_s(name, L"Local\\ViceFramework.Catalog.%lu", GetCurrentProcessId());
        HANDLE h = CreateMutexW(nullptr, FALSE, name);
        if (!h) return false;
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(h);
            return false;
        }
        marker_ = h;
        return true;
    }
    void release() noexcept {
        if (marker_) {
            CloseHandle(marker_);
            marker_ = nullptr;
        }
    }
    ~Owner() { release(); }
};
} // namespace vf::win
