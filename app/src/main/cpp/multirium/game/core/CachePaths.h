#pragma once
#include <string>
#include <vector>
#include <cstddef>
namespace CachePaths {
// No modifications to resource files. Reject ambiguous case and symlinks.
std::string Normalise(const std::string& path);
std::string Resolve(const std::string& root, const std::string& path);
std::string Absolute(const std::string& root, const std::string& relative);
std::string PackagedAssetKey(const std::string& path);
bool NewCache(const char* root);
struct ImageList { std::vector<std::string> paths; std::string error; };
ImageList ReadArchives(const std::string& root);
ImageList ReadImages(const std::string& root, size_t capacity, size_t nameCapacity);
}
