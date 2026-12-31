#pragma once

#include <filesystem>
#include <ios>
#include <string>

// The save file of the F5 and F7 keys. Creates its folder.
std::filesystem::path saveStatePath();

// Writes a new file and then puts it in the place of the old one, which stays when that fails.
bool replaceFile(const std::filesystem::path& path, const std::string& text, std::ios::openmode mode = std::ios::out);

std::string jsonEscape(const std::string& s);
// Where the {...} of a key begins and ends. For blocks without blocks inside.
bool jsonBlock(const std::string& s, const std::string& key, size_t& start, size_t& end);
// The first value with this key after start. False when it is missing or has another type.
bool jsonNumberAt(const std::string& s, const std::string& key, size_t start, double& out);
bool jsonStringAt(const std::string& s, const std::string& key, size_t start, std::string& out);
