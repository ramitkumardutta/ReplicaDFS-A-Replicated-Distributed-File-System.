#pragma once

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace dfs {
inline std::pair<std::string, unsigned short> split_endpoint(const std::string& endpoint) {
  const auto colon = endpoint.rfind(':');
  if (colon == std::string::npos) throw std::runtime_error("endpoint must be host:port");
  const auto port = std::stoul(endpoint.substr(colon + 1));
  if (port == 0 || port > 65535) throw std::runtime_error("invalid port");
  return {endpoint.substr(0, colon), static_cast<unsigned short>(port)};
}
inline std::filesystem::path safe_storage_path(const std::filesystem::path& root, std::string virtual_path) {
  while (!virtual_path.empty() && (virtual_path.front() == '/' || virtual_path.front() == '\\')) virtual_path.erase(virtual_path.begin());
  const std::filesystem::path relative = std::filesystem::path(virtual_path).lexically_normal();
  if (relative.empty() || relative.is_absolute()) throw std::runtime_error("invalid virtual path");
  for (const auto& part : relative) if (part == "..") throw std::runtime_error("path traversal rejected");
  return root / relative;
}
inline std::vector<char> read_file(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary | std::ios::ate);
  if (!input) throw std::runtime_error("cannot open " + path.string());
  const auto size = input.tellg();
  if (size < 0) throw std::runtime_error("cannot read " + path.string());
  std::vector<char> data(static_cast<std::size_t>(size));
  input.seekg(0); if (!data.empty()) input.read(data.data(), static_cast<std::streamsize>(data.size()));
  if (!input && !data.empty()) throw std::runtime_error("cannot read " + path.string());
  return data;
}
inline void write_file_atomically(const std::filesystem::path& path, const std::vector<char>& data) {
  std::filesystem::create_directories(path.parent_path());
  const auto temporary = path.string() + ".part";
  { std::ofstream output(temporary, std::ios::binary | std::ios::trunc); if (!output) throw std::runtime_error("cannot write " + path.string()); output.write(data.data(), static_cast<std::streamsize>(data.size())); if (!output) throw std::runtime_error("cannot write " + path.string()); }
  std::error_code error; std::filesystem::rename(temporary, path, error);
  if (error) { std::filesystem::remove(path, error); error.clear(); std::filesystem::rename(temporary, path, error); if (error) throw std::runtime_error("cannot finalize " + path.string()); }
}
inline std::vector<std::string> split(const std::string& text, char delimiter) { std::vector<std::string> result; std::istringstream input(text); std::string item; while (std::getline(input, item, delimiter)) if (!item.empty()) result.push_back(item); return result; }
inline std::string join(const std::vector<std::string>& values, char delimiter) { std::ostringstream output; for (std::size_t i = 0; i < values.size(); ++i) { if (i) output << delimiter; output << values[i]; } return output.str(); }
}  // namespace dfs
