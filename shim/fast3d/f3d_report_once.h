// SPDX-License-Identifier: GPL-3.0-or-later
// A fault the renderer reports speaks once per distinct message and is counted after: a repeat is silent, a different fault
// always speaks. No global budget hides a real fault behind earlier noise, and a count says how often a cause happened.
#pragma once
#include <map>
#include <mutex>
#include <string>

namespace N64c {
class ReportOnce {
  public:
    // Counts one occurrence. True the first time this message is seen: the caller prints its line then.
    bool First(const std::string& message)
    {
        const std::lock_guard<std::mutex> lock(mutex);
        return ++counts[message] == 1;
    }
    // How often the message was counted.
    unsigned long Count(const std::string& message)
    {
        const std::lock_guard<std::mutex> lock(mutex);
        const auto found = counts.find(message);
        return found == counts.end() ? 0 : found->second;
    }

  private:
    std::mutex mutex;
    std::map<std::string, unsigned long> counts;
};
} // namespace N64c
