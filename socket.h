#pragma once

#include <cstring>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
constexpr socket_t invalid_socket = INVALID_SOCKET;
inline void close_socket(socket_t socket) { closesocket(socket); }
inline std::string socket_error() { return "socket error " + std::to_string(WSAGetLastError()); }
class SocketRuntime {
 public:
  SocketRuntime() { WSADATA data{}; if (WSAStartup(MAKEWORD(2, 2), &data) != 0) throw std::runtime_error("WSAStartup failed"); }
  ~SocketRuntime() { WSACleanup(); }
};
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
constexpr socket_t invalid_socket = -1;
inline void close_socket(socket_t socket) { close(socket); }
inline std::string socket_error() { return std::strerror(errno); }
class SocketRuntime {};
#endif

class Socket {
 public:
  Socket() = default;
  explicit Socket(socket_t value) : value_(value) {}
  ~Socket() { reset(); }
  Socket(const Socket&) = delete;
  Socket& operator=(const Socket&) = delete;
  Socket(Socket&& other) noexcept : value_(other.release()) {}
  Socket& operator=(Socket&& other) noexcept { reset(other.release()); return *this; }
  socket_t get() const { return value_; }
  bool valid() const { return value_ != invalid_socket; }
  socket_t release() { socket_t result = value_; value_ = invalid_socket; return result; }
  void reset(socket_t value = invalid_socket) { if (valid()) close_socket(value_); value_ = value; }
 private:
  socket_t value_ = invalid_socket;
};

inline Socket listen_on(unsigned short port) {
  Socket listener(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
  if (!listener.valid()) throw std::runtime_error("socket: " + socket_error());
  int enabled = 1;
  setsockopt(listener.get(), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&enabled), sizeof(enabled));
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  address.sin_port = htons(port);
  if (bind(listener.get(), reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) throw std::runtime_error("bind: " + socket_error());
  if (listen(listener.get(), SOMAXCONN) != 0) throw std::runtime_error("listen: " + socket_error());
  return listener;
}

inline Socket connect_to(const std::string& host, unsigned short port) {
  addrinfo hints{};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* results = nullptr;
  const int rc = getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &results);
  if (rc != 0) throw std::runtime_error("getaddrinfo failed for " + host);
  Socket connection;
  for (addrinfo* current = results; current != nullptr; current = current->ai_next) {
    Socket candidate(::socket(current->ai_family, current->ai_socktype, current->ai_protocol));
    if (candidate.valid() && connect(candidate.get(), current->ai_addr, static_cast<int>(current->ai_addrlen)) == 0) { connection = std::move(candidate); break; }
  }
  freeaddrinfo(results);
  if (!connection.valid()) throw std::runtime_error("connect to " + host + ": " + socket_error());
  return connection;
}
