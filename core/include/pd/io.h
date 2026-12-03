// File helpers for tests and tools. The Qt app reads files with QFile instead
// (std::ifstream cannot open non-ASCII paths with MinGW on Windows).
#pragma once

#include <string>

namespace pd {

// Reads a whole file as bytes. Throws std::runtime_error if it cannot be opened.
std::string readTextFile(const std::string& path);

}  // namespace pd
