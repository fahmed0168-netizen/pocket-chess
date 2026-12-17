#pragma once
#include <string>
#include <atomic>
#include <functional>
#include <filesystem>
namespace catalog {
inline constexpr wchar_t label[]=L"Stockfish 17.1 (64-bit baseline)";
inline constexpr wchar_t program[]=L"stockfish-17.1-x86-64.exe";
inline constexpr wchar_t source[]=L"https://github.com/official-stockfish/Stockfish/releases/download/sf_17.1/stockfish-windows-x86-64.zip";
std::filesystem::path appDir();
using Progress=std::function<void(int,const std::wstring&)>;
std::wstring download(const std::filesystem::path& staging,const std::atomic<bool>& cancel,const Progress& update);
std::wstring unpack(const std::filesystem::path& archive,const std::filesystem::path& output);
}
