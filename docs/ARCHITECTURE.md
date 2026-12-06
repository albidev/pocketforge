# Architecture

Gaming and native applications are peer capabilities. Start with stock Linux and TreeFrogUI/PicoArch adapter; do not require kernel replacement. Use exclusive foreground ownership of display, audio and input; release resources on exit and restore gaming frontend. HAL abstracts framebuffer, input, audio, storage and power. Host CLI builds and deploys to staging first. C SDK and CMake are proposed initial choices. Desktop simulation is a separate backend. Measure memory, frame pacing, startup, audio and save compatibility against baseline. No background AI services required.

## Hardware gates
Confirm live CPU/ABI, RAM, framebuffer format, input protocol, USB roles and boot compatibility before claiming support. Custom kernel and wireless support remain experimental.
