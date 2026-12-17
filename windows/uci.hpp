#pragma once
#include "../session.hpp"
#include <mutex>
#include <memory>
namespace chess {
struct UciInfo {std::mutex lock;std::string name,author,strength;};
External uciEngine(std::wstring path,std::shared_ptr<UciInfo> info);
}
