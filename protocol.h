#pragma once

#include "common/socket.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace dfs {
constexpr std::size_t kMaxBodyBytes = 256U * 1024U * 1024U;
constexpr std::size_t kMaxHeaderBytes = 64U * 1024U;

struct Message { std::string command; std::map<std::string, std::string> headers; std::vector<char> body; };

inline bool send_all(socket_t socket, const char* data, std::size_t length) {
  while (length > 0) {
    const int sent = send(socket, data, static_cast<int>(std::min<std::size_t>(length, 1U << 20)), 0);
    if (sent <= 0) return false;
    data += sent; length -= static_cast<std::size_t>(sent);
  }
  return true;
}
inline bool recv_all(socket_t socket, char* data, std::size_t length) {
  while (length > 0) {
    const int received = recv(socket, data, static_cast<int>(std::min<std::size_t>(length, 1U << 20)), 0);
    if (received <= 0) return false;
    data += received; length -= static_cast<std::size_t>(received);
  }
  return true;
}
inline uint64_t host_to_network64(uint64_t value) {
  const uint32_t probe = 1;
  if (*reinterpret_cast<const unsigned char*>(&probe) == 0) return value;
  return (static_cast<uint64_t>(htonl(static_cast<uint32_t>(value))) << 32) | htonl(static_cast<uint32_t>(value >> 32));
}
inline uint64_t network_to_host64(uint64_t value) { return host_to_network64(value); }

inline bool send_message(socket_t socket, const Message& message) {
  std::ostringstream header;
  header << message.command << '\n' << "Content-Length:" << message.body.size() << '\n';
  for (const auto& [key, value] : message.headers) header << key << ':' << value << '\n';
  const std::string serialized = header.str();
  if (serialized.size() > kMaxHeaderBytes || message.body.size() > kMaxBodyBytes) return false;
  const uint32_t header_size = htonl(static_cast<uint32_t>(serialized.size()));
  return send_all(socket, reinterpret_cast<const char*>(&header_size), sizeof(header_size)) &&
         send_all(socket, serialized.data(), serialized.size()) &&
         (message.body.empty() || send_all(socket, message.body.data(), message.body.size()));
}

inline bool receive_message(socket_t socket, Message& message, std::string& error) {
  uint32_t network_size = 0;
  if (!recv_all(socket, reinterpret_cast<char*>(&network_size), sizeof(network_size))) { error = "connection closed"; return false; }
  const std::size_t header_size = ntohl(network_size);
  if (header_size == 0 || header_size > kMaxHeaderBytes) { error = "invalid header size"; return false; }
  std::string header(header_size, '\0');
  if (!recv_all(socket, header.data(), header.size())) { error = "incomplete header"; return false; }
  std::istringstream input(header);
  if (!std::getline(input, message.command) || message.command.empty()) { error = "missing command"; return false; }
  message.headers.clear();
  std::string line;
  std::size_t body_size = 0;
  while (std::getline(input, line)) {
    const auto colon = line.find(':');
    if (colon == std::string::npos) { error = "malformed header"; return false; }
    const std::string key = line.substr(0, colon);
    const std::string value = line.substr(colon + 1);
    if (key == "Content-Length") { try { body_size = static_cast<std::size_t>(std::stoull(value)); } catch (...) { error = "bad content length"; return false; } }
    else message.headers[key] = value;
  }
  if (body_size > kMaxBodyBytes) { error = "body too large"; return false; }
  message.body.resize(body_size);
  if (body_size && !recv_all(socket, message.body.data(), body_size)) { error = "incomplete body"; return false; }
  return true;
}

inline std::string header(const Message& message, const std::string& key) {
  const auto found = message.headers.find(key); return found == message.headers.end() ? "" : found->second;
}
inline Message reply(const std::string& status, std::map<std::string, std::string> headers = {}, std::vector<char> body = {}) {
  return Message{status, std::move(headers), std::move(body)};
}
}  // namespace dfs
