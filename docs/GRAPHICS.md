# Graphics SDK — experimental

The initial renderer owns no hardware resources. Applications draw into caller-owned RGB888 surfaces with explicit stride. The SDL2 desktop backend presents a 640x480 logical surface. The initial scene is a geometric smoke test, not the final launcher or text-rendering demo.

On macOS: brew install sdl2 pkgconf

    make test-graphics
    make desktop
    ./build/graphics-desktop

Escape closes the simulator. The Linux framebuffer backend is deliberately deferred until live pixel format, stride, mapping and exclusive display ownership are verified. No changes to firmware or gaming runtime. LVGL is optional future work.
