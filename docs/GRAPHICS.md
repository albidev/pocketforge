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
| `pf_input.h` | Logical actions `pf_action` (D-pad, A, B) and stable names |
| `pf_widgets.h` | `pf_round_rect`, `pf_header`, `pf_footer` (disabled A with reason), list rows, paging hint, `pf_list_move` |

`pf_launcher.h` composes them; only launcher content (mode cards, icons, platform names, state machine) stays in `launcher.c`. Colors outside `pf_theme.h` fail `make test-ui-tokens`. A visual change to a shared widget changes launcher frame hashes and needs review (see EXECUTION_QUEUE Q03).

Escape closes the simulator. The Linux framebuffer backend is deliberately deferred until live pixel format, stride, mapping and exclusive display ownership are verified. No changes to firmware or gaming runtime. LVGL is optional future work.
