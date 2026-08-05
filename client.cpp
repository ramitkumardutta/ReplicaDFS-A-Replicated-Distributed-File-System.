#include "common/protocol.h"
#include "common/utils.h"

#include <filesystem>
#include <iostream>

using namespace dfs;

struct Node { std::string id; std::string host; unsigned short port{}; };

static Message metadata_request(const std::string& endpoint, const Message& request) {
  const auto [host, port] = split_endpoint(endpoint); Socket metadata = connect_to(host, port);
  if (!send_message(metadata.get(), request)) throw std::runtime_error("could not send metadata request");
  Message response; std::string error; if (!receive_message(metadata.get(), response, error)) throw std::runtime_error("metadata response: " + error); return response;
}
static std::vector<Node> parse_nodes(const std::string& encoded) {
  std::vector<Node> nodes;
  for (const auto& item : split(encoded, ',')) { const auto fields = split(item, '@'); if (fields.size() != 3) continue; nodes.push_back(Node{fields[0], fields[1], static_cast<unsigned short>(std::stoul(fields[2]))}); }
  return nodes;
}
static Message node_request(const Node& node, const Message& request) {
  Socket connection = connect_to(node.host, node.port); if (!send_message(connection.get(), request)) throw std::runtime_error("could not send storage request");
  Message response; std::string error; if (!receive_message(connection.get(), response, error)) throw std::runtime_error("storage response: " + error); return response;
}
static void require_ok(const Message& response) { if (response.command != "OK") throw std::runtime_error(header(response, "Message").empty() ? "request failed" : header(response, "Message")); }

static int put(const std::string& endpoint, const std::filesystem::path& local, const std::string& remote) {
  const auto content = read_file(local); if (content.size() > kMaxBodyBytes) throw std::runtime_error("file exceeds 256 MiB protocol limit");
  const Message plan = metadata_request(endpoint, Message{"PUT_PLAN", {}, {}}); require_ok(plan); const auto nodes = parse_nodes(header(plan, "Nodes"));
  if (nodes.empty()) throw std::runtime_error("metadata returned no storage nodes");
  std::vector<std::string> stored;
  for (const auto& node : nodes) { try { const Message response = node_request(node, Message{"PUT", {{"Path", remote}}, content}); require_ok(response); stored.push_back(node.id); std::cout << "stored replica on " << node.id << '\n'; } catch (const std::exception& exception) { std::cerr << "replica " << node.id << " failed: " << exception.what() << '\n'; } }
  if (stored.size() != nodes.size()) throw std::runtime_error("upload not committed: replication target was not met");
  const Message committed = metadata_request(endpoint, Message{"COMMIT", {{"Path", remote}, {"Size", std::to_string(content.size())}, {"Replicas", join(stored, ',')}}, {}}); require_ok(committed);
  std::cout << "committed " << remote << " with " << stored.size() << " replicas\n"; return 0;
}
static int get(const std::string& endpoint, const std::string& remote, const std::filesystem::path& local) {
  const Message plan = metadata_request(endpoint, Message{"GET_PLAN", {{"Path", remote}}, {}}); require_ok(plan);
  for (const auto& node : parse_nodes(header(plan, "Nodes"))) { try { const Message response = node_request(node, Message{"GET", {{"Path", remote}}, {}}); require_ok(response); write_file_atomically(local, response.body); std::cout << "downloaded from " << node.id << " to " << local.string() << '\n'; return 0; } catch (const std::exception& exception) { std::cerr << "replica " << node.id << " failed: " << exception.what() << '\n'; } }
  throw std::runtime_error("all replicas unavailable");
}
static int remove_file(const std::string& endpoint, const std::string& remote) {
  const Message plan = metadata_request(endpoint, Message{"DELETE", {{"Path", remote}}, {}}); require_ok(plan);
  for (const auto& node : parse_nodes(header(plan, "Nodes"))) { try { require_ok(node_request(node, Message{"DELETE", {{"Path", remote}}, {}})); } catch (const std::exception& exception) { std::cerr << "warning: " << node.id << ": " << exception.what() << '\n'; } }
  std::cout << "removed metadata entry for " << remote << '\n'; return 0;
}

int main(int argc, char* argv[]) {
  if (argc < 3) { std::cerr << "Usage: dfs_client <metadata-host:port> <put|get|list|delete> [args]\n"; return 1; }
  const std::string endpoint = argv[1], command = argv[2];
  try {
    SocketRuntime runtime;
    if (command == "put" && argc == 5) return put(endpoint, argv[3], argv[4]);
    if (command == "get" && argc == 5) return get(endpoint, argv[3], argv[4]);
    if (command == "delete" && argc == 4) return remove_file(endpoint, argv[3]);
    if (command == "list" && argc == 3) { const auto response = metadata_request(endpoint, Message{"LIST", {}, {}}); require_ok(response); std::cout.write(response.body.data(), static_cast<std::streamsize>(response.body.size())); return 0; }
    std::cerr << "Usage:\n  dfs_client <metadata-host:port> put <local-file> <remote-path>\n  dfs_client <metadata-host:port> get <remote-path> <local-file>\n  dfs_client <metadata-host:port> list\n  dfs_client <metadata-host:port> delete <remote-path>\n";
    return 1;
  } catch (const std::exception& exception) { std::cerr << "client: " << exception.what() << '\n'; return 1; }
}
