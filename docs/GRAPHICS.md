# Graphics SDK — experimental

The initial renderer owns no hardware resources. Applications draw into caller-owned RGB888 surfaces with explicit stride. The SDL2 desktop backend presents a 640x480 logical surface. The initial scene is a geometric smoke test, not the final launcher or text-rendering demo.

On macOS: brew install sdl2 pkgconf

    make test-graphics
    make desktop
    ./build/graphics-desktop

## Shared UI SDK (W02, Q05)
Every screen draws through these portable C headers (no SDL, no heap, stateless):

| Header | Contents |
|---|---|
| `pf_graphics.h` | Surface, `pf_rect`, `pf_clear`, `pf_surface_hash` (frame goldens) |
| `pf_theme.h` | Design tokens from UI_DESIGN.md (`PF_COLOR_*`), mode accents (`pf_mode_accent`), reference layout (`PF_MARGIN`, `PF_LIST_*`, `PF_FOOTER_*`) |
| `pf_text.h` | 5x7 bitmap font, UTF-8 decoding (`pf_utf8_next`), fallback box, `pf_text_draw`, `_fit` (ellipsis), `_right` |
| `pf_input.h` | Logical actions (D-pad, A/B, Y search, L1/R1 paging) and stable names |
| `pf_widgets.h` | Header/footer, list rows, page hint/indicator, `pf_list_move` |

All drawing functions accept any `int` position and clip to the surface without integer
overflow; text scales outside 1–16 draw nothing and rounded-rect radii clamp to half
the smaller side. `pf_launcher.h` composes the shared SDK; Q08a's search keys,
magnifier and cursor are launcher-specific pixel content. Q08c adds the shared
`pf_list_page_indicator` widget; it uses only theme tokens. `make test-ui-tokens`
compares exact token definitions and compiled values with UI_DESIGN.md and lints
themed sources for color-like constants; the lint is a heuristic, not a proof.
Visual changes to shared widgets change launcher frame hashes and need review.

The desktop key map is arrows, Enter/Z for A, Backspace/X for B, Y for search,
Q/PageUp for L1, and W/PageDown for R1. SDL controller Y maps to
`SDL_CONTROLLER_BUTTON_Y`; SDL face-button names are positional and are not an
HC1600 hardware mapping. Physical button codes remain unverified. In lists, L1/R1
page and Y searches contextually; Y is a no-op on Home, Mode and the keyboard.
Escape closes the simulator. The Linux framebuffer backend remains deferred until
live pixel format, stride, mapping and exclusive display ownership are verified.
No firmware or gaming-runtime changes are included. LVGL is optional future work.
