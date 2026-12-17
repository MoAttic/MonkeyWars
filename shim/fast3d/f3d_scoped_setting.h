// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace N64c {
// A setting the patched Fast3D reads while one call runs: held for the scope and put back on every way out of it, an early
// return or an exception included.
template <class T> class ScopedSetting {
  public:
    ScopedSetting(T& slot, T value) : slot(slot), saved(slot) { slot = value; }
    ~ScopedSetting() { slot = saved; }
    ScopedSetting(const ScopedSetting&) = delete;
    ScopedSetting& operator=(const ScopedSetting&) = delete;

  private:
    T& slot;
    T saved;
};
} // namespace N64c
