# GTA City - C++

A GTA-style 3D game built with pure C++ and legacy OpenGL. Single file, no external dependencies beyond GLFW and OpenGL.

## Build

```bash
# Install GLFW if needed:
sudo apt install libglfw3-dev   # Ubuntu/Debian
# or: sudo pacman -S glfw       # Arch

# Build:
make
# or manually:
g++ -o gta main.cpp -lglfw -lGL -lm -std=c++17

# Run:
./gta
```

## Controls

### On Foot
| Key | Action |
|-----|--------|
| **W/A/S/D** | Move |
| **Shift** | Run |
| **Space** | Jump |
| **Mouse** | Look around (orbit camera) |
| **Scroll** | Zoom in/out |
| **E** | Enter nearby car |
| **ESC** | Quit |

### In Car
| Key | Action |
|-----|--------|
| **W** | Accelerate |
| **S** | Brake / Reverse |
| **A/D** | Steer |
| **E** | Exit car |
| **Mouse** | Look around |

## Features
- 🏙️ Procedural city with buildings, roads, and sidewalks
- 🚗 7 drivable cars with physics (momentum, friction, collision)
- 🚶 10 NPCs walking around the city
- 👤 Third-person camera with player character (animated humanoid)
- 🌅 Day/night cycle with dynamic lighting
- ❤️ HUD: health bar, speed indicator, minimap
- 💥 Building collision detection (AABB)

## Screenshot
It's a retro-style 3D city. Think PS1-era GTA. Enjoy! 🎮
