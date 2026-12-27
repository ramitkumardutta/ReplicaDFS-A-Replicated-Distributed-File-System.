# Replica-Distributed-File-System

A compact, runnable distributed file system written in C++17. It is deliberately sized for a portfolio project rather than production, but its architecture mirrors real systems: a metadata control plane chooses replica placement, storage nodes persist file blocks, and a CLI coordinates uploads and reads.

## What it demonstrates

- TCP client/server networking with a framed, binary-safe application protocol.
- Metadata-managed namespace, replica placement, node heartbeats, and durable metadata snapshots.
- Three-way replication, atomic storage writes, retrying reads from alternate replicas, and basic path-traversal protection.
- Concurrent connection handling with one worker thread per request.
- Cross-platform socket support for Windows (Winsock) and Linux/macOS (POSIX sockets).

## Architecture

```text
                         PUT_PLAN / GET_PLAN / LIST
  dfs_client  <------------------------------------>  metadata_server
      |                                                     |
      | PUT / GET / DELETE                                  | node registry + file -> replicas
      +------------------------+----------------------------+
                               |                            |
                         storage_node 1              storage_node 2 / 3
                         storage1/                   storage2/, storage3/
```

The metadata server persists committed file records in `metadata.db`. Storage nodes send a registration heartbeat every 10 seconds. Uploads are committed only after all replicas selected by the metadata server acknowledge the write, so an interrupted upload never appears in the distributed namespace.

## Build

Requires CMake 3.16+ and a C++17 compiler.

```powershell
cmake -S . -B build
cmake --build build --config Release
```

On Windows, executables are placed under `build/Release/`. On Unix-like systems they are normally under `build/`.

## Run a local three-node cluster

Open four terminals from the project root. The commands below show the Windows build layout; replace `./build/Release/` with `./build/` on Linux/macOS.

```powershell
./build/Release/metadata_server.exe --port 9000 --replication 3
```

```powershell
./build/Release/storage_node.exe --id node1 --port 9101 --data-dir storage1 --metadata 127.0.0.1:9000
./build/Release/storage_node.exe --id node2 --port 9102 --data-dir storage2 --metadata 127.0.0.1:9000
./build/Release/storage_node.exe --id node3 --port 9103 --data-dir storage3 --metadata 127.0.0.1:9000
```

Wait for the storage nodes to log their startup (or about 10 seconds for their first heartbeat), then use a fifth terminal:

```powershell
./build/Release/dfs_client.exe 127.0.0.1:9000 put .\README.md /docs/readme-copy.md
./build/Release/dfs_client.exe 127.0.0.1:9000 list
./build/Release/dfs_client.exe 127.0.0.1:9000 get /docs/readme-copy.md .\downloaded.md
./build/Release/dfs_client.exe 127.0.0.1:9000 delete /docs/readme-copy.md
```

For computers on a LAN, start each storage node with `--host <reachable-ip>` and point the client at the metadata server's reachable IP address.

## Protocol and design notes

Every request uses a length-prefixed text header plus an optional binary body. The primary commands are `REGISTER`, `PUT_PLAN`, `COMMIT`, `GET_PLAN`, `PUT`, `GET`, `DELETE`, and `LIST`.

This project stores complete files at each replica and supports files up to 256 MiB per request. It intentionally does not implement chunking, consensus, authentication, checksums, rebalancing, or a quorum-based metadata service. Those are natural next milestones for a more advanced version.

<!-- ## Resume description

> Built a C++17 distributed file system with a TCP metadata service and replicated storage nodes; implemented binary-safe framed messaging, durable metadata snapshots, three-way replication, heartbeat-based node discovery, atomic writes, and replica failover reads. -->
