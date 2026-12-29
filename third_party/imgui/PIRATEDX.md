# Dear ImGui dependency

- Version: v1.91.9b, pinned from https://github.com/ocornut/imgui/tree/v1.91.9b
- License: MIT; see LICENSE.txt. The runtime copy is licenses/DearImGui-LICENSE.txt.
- Included: core, Win32 and DX11 backends. No demo application or demo window.
- Local changes: the DX11 backend includes `src/pirate_imgui_shader_cache.h` and calls `PirateCompileImGuiShader` for its original vertex/pixel Shader strings. Shader bodies, input formats and backend lifetime handling are unchanged.
- `tools/precompile_imgui.py` extracts those exact C string literals, including C line continuation handling, and builds two matching cached blobs. `tools/check_dx11_delivery.py` includes their report in the artifact audit.
- The UI loads Segoe UI from the installed Windows font directory; system fonts are not copied into the repository or distribution.
