# Icebound — Iceberg Brawler (UE 5.3 + Custom C++ Net/DSA)

**Icebound (Iceberg Brawler)** is a 3D LAN multiplayer physics-based arena brawler built with **Unreal Engine 5.3.2 (C++)**, custom **non-STL Data Structures & Algorithms (`Source/DSA/`)**, custom **Winsock2 TCP/UDP networking (`Source/CN/`, `ServerApp/`)**, and rigged **Blender** character models (`Saved/BlenderExports/`).

---

## How to Run the Game

### Prerequisites
- **Windows 10/11**
- **Unreal Engine 5.3.2** (with Visual Studio 2022 C++ toolchain to compile `Dsa_sample_agEditor` on first open)
- *(Optional)* **Blender 5.2+** to edit `Saved/BlenderExports/Bjorn/Bjorn_Rigged_Animated.blend`
- *(Optional)* **MinGW-w64 (`g++`)** if you want to recompile `ServerApp/IcebergServer.exe` or unit tests

### Option 1: Quick Solo Test (Recommended)
1. Clone the repository and open `Dsa_sample_ag.uproject` in **Unreal Engine 5.3**.
   - If Unreal asks to rebuild missing `Dsa_sample_ag` modules, click **Yes** (or run Unreal's `Build.bat Dsa_sample_agEditor Win64 Development -Project="...\Dsa_sample_ag.uproject"`).
2. The startup map `/Game/Maps/IcebergArena` loads automatically.
3. Click **Play** in Unreal Editor.
4. Enter a player name, select **Polar Bear** (BJORN), and click **SOLO TEST (AUTO-SERVER)**.
   - The client automatically launches `ServerApp/IcebergServer.exe` locally and connects to `127.0.0.1` (TCP `7777` / UDP `7778`).

### Option 2: LAN Multiplayer (Multiple Players)
1. On the host machine, start **`ServerApp/IcebergServer.exe`** (opens the standalone server dashboard and listens on TCP `7777` & UDP `7778`).
2. Launch the game on up to 5 clients, enter the host machine's **LAN IP** (`127.0.0.1` for same-PC testing), click **Connect**, pick your animal fighter, and start the match.

### Controls
| Action | Input |
| :--- | :--- |
| Move | `W` `A` `S` `D` |
| Camera | Mouse |
| Sprint (momentum knockback) | `Left Shift` |
| Jump | `Space` |
| Punch | `Left Mouse Button` |
| Kick | `Right Mouse Button` |
| Defend / Guard | `Q` |
| Dodge | `E` |

---

## Editing the 3D Models (Blender)
- **BJORN (Polar Bear)**: Open `Saved/BlenderExports/Bjorn/Bjorn_Rigged_Animated.blend` in Blender (all textures are packed, and the `N` sidebar includes the **BJORN Moveset** animation preview panel).
- A standalone glTF export is at `Saved/BlenderExports/Bjorn/Bjorn_Rigged_Animated.glb`, and Unreal Engine FBX meshes/animations/textures are under `Saved/BlenderExports/Animals/`.

---

## Repository Structure
- `Source/DSA/` — Custom non-STL C++17 data structures and algorithms (`TCustomDynamicArray`, `TCustomHashMap`, `TCustomSinglyLinkedList`, `TCustomDoublyLinkedList`, `TCustomQueue`, `TCustomCircularQueue`, `TCustomPriorityQueue`, `FCustomSort`, `FCustomSearch`) with complexity docs (`Source/DSA/README.md`)
- `Source/CN/` — Custom WinSock2 networking modules (TCP stream framing & sockets, UDP sequence tracking & LAN discovery, packet serialization, Match ID router, protocol contract, and latency/packet monitoring — `Source/CN/README.md`)
- `Source/Dsa_sample_ag/` — UE 5.3 C++ game module (arena, character, `UCustomNetSubsystem`, Slate UI, game mode)
- `Shared/Tests/` — Standalone DSA unit tests (`TestDSA.cpp`), CN unit tests (`TestNet.cpp`), and multi-match integration tests (`TestServerIntegration.cpp`)
- `ServerApp/` — Standalone Windows multi-match dedicated server + Win32 dashboard (`IcebergServer.exe`, up to 5 concurrent isolated matches)
- `Content/` — Unreal Engine 5.3 maps, materials, skeletal meshes, textures, and animations
- `Config/` — Engine and input configuration (`DefaultEngine.ini`, `DefaultInput.ini`)
- `Saved/BlenderExports/` — Editable `.blend`, `.glb`, `.fbx`, and PNG texture assets
