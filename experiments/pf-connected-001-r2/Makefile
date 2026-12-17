HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
SYSROOT ?= /usr/mipsel-linux-gnu
R1 = ../pf-launcher-001-r1
SDKROOT = ../../sdk
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -I$(SDKROOT)/include -I$(R1)
MIPS = -march=mips32 -mabi=32 -EL -mhard-float -mfp32
SDK_NAMES = graphics text widgets launcher launcher_saved launcher_view play launcher_apps
SDK_NAMES += catalog storage_id gaming_state_core emulator registry gaming_registry
SDK_NAMES += connected keyboard qr
SDK = $(addprefix $(SDKROOT)/src/,$(addsuffix .c,$(SDK_NAMES))) $(SDKROOT)/vendor/qrcodegen/qrcodegen.c
CORE = core.c usb_discovery.c $(R1)/input_ipc.c $(SDK)
PROBE_GRAPHICS = $(SDKROOT)/src/graphics.c $(SDKROOT)/src/text.c
FRONTEND_PROBE = frontend_worker_probe.c status_worker.c $(R1)/input_ipc.c $(PROBE_GRAPHICS)
.PHONY: fixture test-host cross test-qemu test-stock-threads test-stock-shared-worker build-stock-frontend-worker cross-timing test-stock-status-composition build-stock-frontend-status build-stock-launcher-async-status build-stock-launcher-auto-status
build:
	mkdir -p build
fixture: | build
	PYTHONPATH=../../src python3 fixtures.py
test-host: fixture
	sh -n build_launcher_walk_test.sh
	$(HOST_CC) $(FLAGS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -DPF_R2_SLEEP_GUARD -DPF_R2_WALK_TEST -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c sleep_guard.c sleep_observer.c launcher_async_test_source.c -o build/core-walk-test-host.so
	$(HOST_CC) $(FLAGS) test_launcher_walk_test.c -ldl -o build/test-launcher-walk-test
	./build/test-launcher-walk-test ./build/core-walk-test-host.so
	$(HOST_CC) $(FLAGS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -DPF_R2_SLEEP_GUARD -DPF_R2_WALK_TEST -DPF_R2_CONTINUOUS_POLL -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c sleep_guard.c sleep_observer.c launcher_async_test_source.c -o build/core-continuous-poll-host.so
	$(HOST_CC) $(FLAGS) -DPF_R2_WALK_TEST -DPF_R2_CONTINUOUS_POLL test_launcher_walk_test.c -ldl -o build/test-launcher-continuous-poll
	./build/test-launcher-continuous-poll ./build/core-continuous-poll-host.so
	sh -n stock_supervisor_fixture.sh
	$(HOST_CC) $(FLAGS) supervisor_fixture_wire.c test_supervisor_fixture_wire.c -o build/test-supervisor-fixture-wire
	./build/test-supervisor-fixture-wire
	$(HOST_CC) $(FLAGS) status_supervisor.c supervisor_fixture_wire.c supervisor_fixture_main.c -o build/supervisor-fixture
	python3 test_supervisor_fixture.py ./build/supervisor-fixture
	$(HOST_CC) $(FLAGS) status_supervisor.c supervisor_fixture_wire.c supervisor_fixture_client.c test_supervisor_fixture_client.c -o build/test-supervisor-fixture-client
	./build/test-supervisor-fixture-client
	$(HOST_CC) $(FLAGS) status_supervisor.c supervisor_fixture_wire.c supervisor_fixture_client.c monotonic_clock.c supervisor_fixture_client_probe.c -o build/supervisor-fixture-client-probe
	python3 test_supervisor_client_process.py ./build/supervisor-fixture ./build/supervisor-fixture-client-probe
	$(HOST_CC) $(FLAGS) -DPF_LAUNCHER_TEST -DPF_R2_SUPERVISOR_FIXTURE -fPIC -shared -fvisibility=hidden core.c $(R1)/input_ipc.c $(SDK) status_supervisor.c supervisor_fixture_wire.c supervisor_fixture_client.c status_session.c status_poll_policy.c -o build/core-supervisor-fixture-host.so
	$(HOST_CC) $(FLAGS) supervisor_fixture_wire.c monotonic_clock.c test_launcher_supervisor_fixture.c -ldl -o build/test-launcher-supervisor-fixture
	./build/test-launcher-supervisor-fixture ./build/core-supervisor-fixture-host.so
	python3 test_supervisor_client_process.py ./build/supervisor-fixture ./build/test-launcher-supervisor-fixture ./build/core-supervisor-fixture-host.so
	$(HOST_CC) $(FLAGS) status_supervisor.c test_status_supervisor.c -o build/test-status-supervisor
	./build/test-status-supervisor
	$(HOST_CC) $(FLAGS) status_supervisor.c test_supervisor_process.c -o build/test-supervisor-process
	./build/test-supervisor-process
	sh -n build_launcher_lifecycle_inputs.sh
	sh -n stock_monotonic_clock.sh
	$(HOST_CC) $(FLAGS) monotonic_clock.c test_monotonic_clock.c -o build/test-monotonic-clock
	./build/test-monotonic-clock
	$(HOST_CC) $(FLAGS) monotonic_clock.c status_inputs.c usb_discovery.c test_status_inputs.c -o build/test-status-inputs
	./build/test-status-inputs build/fixtures
	$(HOST_CC) $(FLAGS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -DPF_R2_SLEEP_GUARD -DPF_R2_LIFECYCLE_INPUTS -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c sleep_guard.c sleep_observer.c monotonic_clock.c status_inputs.c launcher_async_test_source.c status_lifecycle.c -o build/core-lifecycle-inputs-host.so
	sh -n build_launcher_sleep_guard.sh
	$(HOST_CC) $(FLAGS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -DPF_R2_SLEEP_GUARD -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c sleep_guard.c sleep_observer.c launcher_async_test_source.c launcher_auto_test_lifecycle.c -o build/core-sleep-guard-host.so
	$(HOST_CC) $(FLAGS) test_launcher_sleep_guard.c -ldl -o build/test-launcher-sleep-guard
	./build/test-launcher-sleep-guard ./build/core-sleep-guard-host.so
	sh -n build_frontend_lifecycle_lab.sh
	$(HOST_CC) $(FLAGS) lifecycle_trace.c test_lifecycle_trace.c -o build/test-lifecycle-trace
	./build/test-lifecycle-trace
	$(HOST_CC) $(FLAGS) -pthread -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden frontend_lifecycle_lab.c lifecycle_trace.c sleep_observer.c status_worker.c status_source.c frontend_status_probe_stub.c $(R1)/input_ipc.c $(PROBE_GRAPHICS) -o build/lifecycle-lab-host.so
	$(HOST_CC) $(FLAGS) test_frontend_lifecycle_lab.c -ldl -o build/test-lifecycle-lab
	./build/test-lifecycle-lab ./build/lifecycle-lab-host.so
	$(HOST_CC) $(FLAGS) sleep_observer.c test_sleep_observer.c -o build/test-sleep-observer
	./build/test-sleep-observer
	$(HOST_CC) $(FLAGS) -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden frontend_sleep_observer.c sleep_observer.c $(PROBE_GRAPHICS) -o build/sleep-observer-host.so
	sh -n build_launcher_auto_session.sh
	$(HOST_CC) $(FLAGS) status_session.c test_status_session.c -o build/test-status-session
	./build/test-status-session
	sh -n build_launcher_auto_status.sh
	sh -n build_launcher_async_status.sh
	sh -n build_frontend_status_probe.sh
	sh -n stock_status_composition.sh
	$(HOST_CC) $(FLAGS) status_poll_policy.c test_status_poll_policy.c -o build/test-status-poll-policy
	./build/test-status-poll-policy
	$(HOST_CC) $(FLAGS) test_status_ui.c $(SDK) -o build/test-status-ui
	./build/test-status-ui
	$(HOST_CC) $(FLAGS) test_status_timing.c status_timing.c $(PROBE_GRAPHICS) -o build/test-status-timing
	./build/test-status-timing
	$(HOST_CC) $(FLAGS) status_source.c test_status_source.c -o build/test-status-source
	./build/test-status-source
	$(HOST_CC) $(FLAGS) -DPF_R2_WALK_TEST status_source.c test_status_source.c -o build/test-status-source-walk
	./build/test-status-source-walk
	$(HOST_CC) $(FLAGS) -pthread status_source.c status_worker.c status_poll_policy.c status_controller.c test_status_source_composition.c -o build/test-status-source-composition
	./build/test-status-source-composition
	$(HOST_CC) $(FLAGS) -pthread status_poll_policy.c status_worker.c test_status_worker.c -o build/test-status-worker
	./build/test-status-worker
	$(HOST_CC) $(FLAGS) -pthread status_poll_policy.c status_worker.c status_controller.c test_status_controller.c -o build/test-status-controller
	./build/test-status-controller
	$(HOST_CC) $(FLAGS) -pthread test_stock_threads.c -o build/test-stock-threads
	./build/test-stock-threads
	$(HOST_CC) $(FLAGS) -pthread -fPIC -shared -fvisibility=hidden status_lifecycle_probe.c status_worker.c status_poll_policy.c -o build/status-probe-host.so
	$(HOST_CC) $(FLAGS) test_status_lifecycle_probe.c -ldl -o build/test-status-probe
	./build/test-status-probe ./build/status-probe-host.so
	$(HOST_CC) $(FLAGS) -pthread -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden $(FRONTEND_PROBE) -o build/frontend-probe-host.so
	$(HOST_CC) $(FLAGS) test_frontend_worker_probe.c $(PROBE_GRAPHICS) -ldl -o build/test-frontend-probe
	./build/test-frontend-probe ./build/frontend-probe-host.so
	$(HOST_CC) $(FLAGS) -pthread -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden frontend_status_probe.c status_source.c status_worker.c frontend_status_probe_stub.c $(R1)/input_ipc.c $(PROBE_GRAPHICS) -o build/frontend-status-probe-host.so
	$(HOST_CC) $(FLAGS) test_frontend_status_probe.c $(PROBE_GRAPHICS) -ldl -o build/test-frontend-status-probe
	./build/test-frontend-status-probe ./build/frontend-status-probe-host.so
	sh test_stock_abi.sh
	$(HOST_CC) $(FLAGS) usb_discovery.c test_discovery.c -o build/test-discovery
	./build/test-discovery build/fixtures
	$(HOST_CC) $(FLAGS) -DPF_LAUNCHER_TEST -fPIC -shared -fvisibility=hidden $(CORE) -o build/core-host.so
	$(HOST_CC) $(FLAGS) $(R1)/test_launcher.c $(SDK) -ldl -o build/test-launcher
	env -u PF_R2_USB_ROOT ./build/test-launcher ./build/core-host.so
	$(HOST_CC) $(FLAGS) $(R1)/test_catalog_launcher.c $(SDK) -ldl -o build/test-catalog-launcher
	env -u PF_R2_USB_ROOT ./build/test-catalog-launcher ./build/core-host.so build/fixture.pfc
	$(HOST_CC) $(FLAGS) test_connected.c usb_discovery.c $(SDK) -ldl -o build/test-connected
	./build/test-connected ./build/core-host.so build/fixtures/match
	$(HOST_CC) $(FLAGS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c launcher_async_test_source.c -o build/core-async-host.so
	$(HOST_CC) $(FLAGS) test_launcher_async_status.c $(SDK) -ldl -o build/test-launcher-async-status
	./build/test-launcher-async-status ./build/core-async-host.so build/fixtures/match
	./build/test-launcher-async-status ./build/core-lifecycle-inputs-host.so build/fixtures/match
	$(HOST_CC) $(FLAGS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c launcher_async_test_source.c status_lifecycle.c -o build/core-auto-locked-host.so
	./build/test-launcher-async-status ./build/core-auto-locked-host.so build/fixtures/match
	$(HOST_CC) $(FLAGS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c launcher_async_test_source.c launcher_auto_test_lifecycle.c -o build/core-auto-host.so
	$(HOST_CC) $(FLAGS) test_launcher_auto_status.c $(SDK) -ldl -o build/test-launcher-auto-status
	./build/test-launcher-auto-status ./build/core-auto-host.so build/fixtures/match
	$(HOST_CC) $(FLAGS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c launcher_async_test_source.c status_lifecycle.c -o build/core-session-locked-host.so
	./build/test-launcher-async-status ./build/core-session-locked-host.so build/fixtures/match
	$(HOST_CC) $(FLAGS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c launcher_async_test_source.c launcher_auto_test_lifecycle.c -o build/core-session-host.so
	$(HOST_CC) $(FLAGS) test_launcher_auto_session.c -ldl -o build/test-launcher-auto-session
	./build/test-launcher-auto-session ./build/core-session-host.so
cross: | build
	rm -f build/SHA256SUMS
	$(CROSS_CC) $(FLAGS) $(MIPS) -fPIC -shared -nostdlib -fno-stack-protector -fvisibility=hidden -ffunction-sections -fdata-sections -Wl,--gc-sections,--no-undefined,--exclude-libs,ALL,--version-script=$(R1)/exports.map $(CORE) -lc -lgcc -o build/libemu_pocketforge.so
	$(READELF) -h -A -d -V --dyn-syms --wide build/libemu_pocketforge.so > build/core.elf.txt
	# Catch new libc versions before the stock machine audit; not a substitute for it.
	sh test_stock_abi.sh
	awk -f check_stock_abi.awk build/core.elf.txt
	sha256sum build/libemu_pocketforge.so > build/SHA256SUMS
test-qemu: cross cross-timing cross-sleep-observer
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -DPF_R2_SLEEP_GUARD -DPF_R2_WALK_TEST -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c sleep_guard.c sleep_observer.c launcher_async_test_source.c -o build/core-walk-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_launcher_walk_test.c -ldl -o build/test-launcher-walk-test-mips
	$(QEMU) -L $(SYSROOT) build/test-launcher-walk-test-mips ./build/core-walk-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -DPF_R2_SLEEP_GUARD -DPF_R2_WALK_TEST -DPF_R2_CONTINUOUS_POLL -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c sleep_guard.c sleep_observer.c launcher_async_test_source.c -o build/core-continuous-poll-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) -DPF_R2_WALK_TEST -DPF_R2_CONTINUOUS_POLL test_launcher_walk_test.c -ldl -o build/test-launcher-continuous-poll-mips
	$(QEMU) -L $(SYSROOT) build/test-launcher-continuous-poll-mips ./build/core-continuous-poll-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) supervisor_fixture_wire.c test_supervisor_fixture_wire.c -o build/test-supervisor-fixture-wire-mips
	$(QEMU) -L $(SYSROOT) build/test-supervisor-fixture-wire-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) status_supervisor.c supervisor_fixture_wire.c supervisor_fixture_main.c -o build/supervisor-fixture-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) status_supervisor.c supervisor_fixture_wire.c supervisor_fixture_client.c test_supervisor_fixture_client.c -o build/test-supervisor-fixture-client-mips
	$(QEMU) -L $(SYSROOT) build/test-supervisor-fixture-client-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -DPF_LAUNCHER_TEST -DPF_R2_SUPERVISOR_FIXTURE -fPIC -shared -fvisibility=hidden core.c $(R1)/input_ipc.c $(SDK) status_supervisor.c supervisor_fixture_wire.c supervisor_fixture_client.c status_session.c status_poll_policy.c -o build/core-supervisor-fixture-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) supervisor_fixture_wire.c monotonic_clock.c test_launcher_supervisor_fixture.c -ldl -o build/test-launcher-supervisor-fixture-mips
	$(QEMU) -L $(SYSROOT) build/test-launcher-supervisor-fixture-mips ./build/core-supervisor-fixture-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) status_supervisor.c test_status_supervisor.c -o build/test-status-supervisor-mips
	$(QEMU) -L $(SYSROOT) build/test-status-supervisor-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) monotonic_clock.c test_monotonic_clock.c -o build/test-monotonic-clock-mips
	$(QEMU) -L $(SYSROOT) build/test-monotonic-clock-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) monotonic_clock.c status_inputs.c usb_discovery.c test_status_inputs.c -o build/test-status-inputs-mips
	$(QEMU) -L $(SYSROOT) build/test-status-inputs-mips build/fixtures
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -DPF_R2_SLEEP_GUARD -DPF_R2_LIFECYCLE_INPUTS -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c sleep_guard.c sleep_observer.c monotonic_clock.c status_inputs.c launcher_async_test_source.c status_lifecycle.c -o build/core-lifecycle-inputs-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -DPF_R2_SLEEP_GUARD -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c sleep_guard.c sleep_observer.c launcher_async_test_source.c launcher_auto_test_lifecycle.c -o build/core-sleep-guard-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_launcher_sleep_guard.c -ldl -o build/test-launcher-sleep-guard-mips
	$(QEMU) -L $(SYSROOT) build/test-launcher-sleep-guard-mips ./build/core-sleep-guard-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) lifecycle_trace.c test_lifecycle_trace.c -o build/test-lifecycle-trace-mips
	$(QEMU) -L $(SYSROOT) build/test-lifecycle-trace-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden frontend_lifecycle_lab.c lifecycle_trace.c sleep_observer.c status_worker.c status_source.c frontend_status_probe_stub.c $(R1)/input_ipc.c $(PROBE_GRAPHICS) -o build/lifecycle-lab-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_frontend_lifecycle_lab.c -ldl -o build/test-lifecycle-lab-mips
	$(QEMU) -L $(SYSROOT) build/test-lifecycle-lab-mips ./build/lifecycle-lab-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) sleep_observer.c test_sleep_observer.c -o build/test-sleep-observer-mips
	$(QEMU) -L $(SYSROOT) build/test-sleep-observer-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden frontend_sleep_observer.c sleep_observer.c $(PROBE_GRAPHICS) -o build/sleep-observer-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) status_session.c test_status_session.c -o build/test-status-session-mips
	$(QEMU) -L $(SYSROOT) build/test-status-session-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) status_poll_policy.c test_status_poll_policy.c -o build/test-status-poll-policy-mips
	$(QEMU) -L $(SYSROOT) build/test-status-poll-policy-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) test_status_ui.c $(SDK) -o build/test-status-ui-mips
	$(QEMU) -L $(SYSROOT) build/test-status-ui-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) test_status_timing.c status_timing.c $(PROBE_GRAPHICS) -o build/test-status-timing-mips
	$(QEMU) -L $(SYSROOT) build/test-status-timing-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) status_source.c test_status_source.c -o build/test-status-source-mips
	$(QEMU) -L $(SYSROOT) build/test-status-source-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -DPF_R2_WALK_TEST status_source.c test_status_source.c -o build/test-status-source-walk-mips
	$(QEMU) -L $(SYSROOT) build/test-status-source-walk-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread status_source.c status_worker.c status_poll_policy.c status_controller.c test_status_source_composition.c -o build/test-status-source-composition-mips
	$(QEMU) -L $(SYSROOT) build/test-status-source-composition-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread status_poll_policy.c status_worker.c test_status_worker.c -o build/test-status-worker-mips
	$(QEMU) -L $(SYSROOT) build/test-status-worker-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread status_poll_policy.c status_worker.c status_controller.c test_status_controller.c -o build/test-status-controller-mips
	$(QEMU) -L $(SYSROOT) build/test-status-controller-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread test_stock_threads.c -o build/test-stock-threads-mips
	$(QEMU) -L $(SYSROOT) build/test-stock-threads-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -fPIC -shared -fvisibility=hidden status_lifecycle_probe.c status_worker.c status_poll_policy.c -o build/status-probe-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_status_lifecycle_probe.c -ldl -o build/test-status-probe-mips
	$(QEMU) -L $(SYSROOT) build/test-status-probe-mips ./build/status-probe-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden $(FRONTEND_PROBE) -o build/frontend-probe-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_frontend_worker_probe.c $(PROBE_GRAPHICS) -ldl -o build/test-frontend-probe-mips
	$(QEMU) -L $(SYSROOT) build/test-frontend-probe-mips ./build/frontend-probe-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden frontend_status_probe.c status_source.c status_worker.c frontend_status_probe_stub.c $(R1)/input_ipc.c $(PROBE_GRAPHICS) -o build/frontend-status-probe-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_frontend_status_probe.c $(PROBE_GRAPHICS) -ldl -o build/test-frontend-status-probe-mips
	$(QEMU) -L $(SYSROOT) build/test-frontend-status-probe-mips ./build/frontend-status-probe-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) usb_discovery.c test_discovery.c -o build/test-discovery-mips
	$(QEMU) -L $(SYSROOT) build/test-discovery-mips build/fixtures
	$(CROSS_CC) $(FLAGS) $(MIPS) -DPF_LAUNCHER_TEST -fPIC -shared -fvisibility=hidden $(CORE) -o build/core-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) $(R1)/test_launcher.c $(SDK) -ldl -o build/test-launcher-mips
	env -u PF_R2_USB_ROOT $(QEMU) -L $(SYSROOT) build/test-launcher-mips ./build/core-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) $(R1)/test_catalog_launcher.c $(SDK) -ldl -o build/test-catalog-launcher-mips
	env -u PF_R2_USB_ROOT $(QEMU) -L $(SYSROOT) build/test-catalog-launcher-mips ./build/core-test-mips.so build/fixture.pfc
	$(CROSS_CC) $(FLAGS) $(MIPS) test_connected.c usb_discovery.c $(SDK) -ldl -o build/test-connected-mips
	$(QEMU) -L $(SYSROOT) build/test-connected-mips ./build/core-test-mips.so build/fixtures/match
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c launcher_async_test_source.c -o build/core-async-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_launcher_async_status.c $(SDK) -ldl -o build/test-launcher-async-status-mips
	$(QEMU) -L $(SYSROOT) build/test-launcher-async-status-mips ./build/core-async-mips.so build/fixtures/match
	$(QEMU) -L $(SYSROOT) build/test-launcher-async-status-mips ./build/core-lifecycle-inputs-mips.so build/fixtures/match
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c launcher_async_test_source.c status_lifecycle.c -o build/core-auto-locked-mips.so
	$(QEMU) -L $(SYSROOT) build/test-launcher-async-status-mips ./build/core-auto-locked-mips.so build/fixtures/match
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c launcher_async_test_source.c launcher_auto_test_lifecycle.c -o build/core-auto-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_launcher_auto_status.c $(SDK) -ldl -o build/test-launcher-auto-status-mips
	$(QEMU) -L $(SYSROOT) build/test-launcher-auto-status-mips ./build/core-auto-mips.so build/fixtures/match
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c launcher_async_test_source.c status_lifecycle.c -o build/core-session-locked-mips.so
	$(QEMU) -L $(SYSROOT) build/test-launcher-async-status-mips ./build/core-session-locked-mips.so build/fixtures/match
	$(CROSS_CC) $(FLAGS) $(MIPS) -pthread -DPF_LAUNCHER_TEST -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -fPIC -shared -fvisibility=hidden $(CORE) status_worker.c status_poll_policy.c status_controller.c status_session.c launcher_async_test_source.c launcher_auto_test_lifecycle.c -o build/core-session-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_launcher_auto_session.c -ldl -o build/test-launcher-auto-session-mips
	$(QEMU) -L $(SYSROOT) build/test-launcher-auto-session-mips ./build/core-session-mips.so

# Local-only: /stock must be the verified read-only vendor library directory.
test-stock-threads: | build
	sh stock_thread_probe.sh

test-stock-shared-worker: | build
	sh stock_shared_worker_probe.sh

# Local-only diagnostic, not the normal core. /stock read-only.
build-stock-frontend-worker: | build
	sh build_frontend_worker_probe.sh

# Separate, manual-only timing variant. The normal artifact is untouched.
cross-timing: | build
	mkdir -p build/status-timing
	rm -f build/status-timing/SHA256SUMS
	$(CROSS_CC) $(FLAGS) $(MIPS) -fPIC -shared -nostdlib -fno-stack-protector -fvisibility=hidden -ffunction-sections -fdata-sections -Wl,--gc-sections,--no-undefined,--exclude-libs,ALL,--version-script=$(R1)/exports.map -DPF_R2_TIMING_DIAG $(CORE) status_timing.c -lc -lgcc -o build/status-timing/libpf_status_timing.so
	$(READELF) -h -A -d -V --dyn-syms --wide build/status-timing/libpf_status_timing.so > build/status-timing/core.elf.txt
	# Catch new libc versions before the stock machine audit; not a substitute for it.
	sh test_stock_abi.sh
	awk -f check_stock_abi.awk build/status-timing/core.elf.txt
	sha256sum build/status-timing/libpf_status_timing.so > build/status-timing/SHA256SUMS

# Local-only stubbed composition using pinned stock runtime, never the deployed core.
test-stock-status-composition: | build
	sh stock_status_composition.sh

# Separate local-only manual status candidate; no automatic polling.
build-stock-frontend-status: | build
	sh build_frontend_status_probe.sh

# Separate local-only manual async launcher candidate; normal core unchanged.
build-stock-launcher-async-status: | build
	sh build_launcher_async_status.sh

# Local-only candidate; the stock lifecycle provider intentionally denies auto activation.
build-stock-launcher-auto-status: | build
	sh build_launcher_auto_status.sh

.PHONY: build-stock-launcher-auto-session
build-stock-launcher-auto-session: | build
	sh build_launcher_auto_session.sh

# Separate read-only observer. No USB, power writes or polling controller.
.PHONY: cross-sleep-observer
cross-sleep-observer: | build
	mkdir -p build/sleep-observer
	$(CROSS_CC) $(FLAGS) $(MIPS) -fPIC -shared -nostdlib -fno-stack-protector -fvisibility=hidden -ffunction-sections -fdata-sections -Wl,--gc-sections,--no-undefined,--exclude-libs,ALL,--version-script=$(R1)/exports.map frontend_sleep_observer.c sleep_observer.c $(PROBE_GRAPHICS) -lc -lgcc -o build/sleep-observer/libpf_sleep_observer.so
	$(READELF) -h -A -d -V --dyn-syms --wide build/sleep-observer/libpf_sleep_observer.so > build/sleep-observer/probe.elf.txt
	sha256sum build/sleep-observer/libpf_sleep_observer.so > build/sleep-observer/SHA256SUMS

.PHONY: build-stock-frontend-lifecycle-lab
build-stock-frontend-lifecycle-lab: | build
	sh build_frontend_lifecycle_lab.sh

.PHONY: build-stock-launcher-sleep-guard
build-stock-launcher-sleep-guard: | build
	sh build_launcher_sleep_guard.sh

.PHONY: build-stock-launcher-lifecycle-inputs test-stock-monotonic-clock
build-stock-launcher-lifecycle-inputs: | build
	sh build_launcher_lifecycle_inputs.sh
test-stock-monotonic-clock: | build
	sh stock_monotonic_clock.sh

.PHONY: test-stock-supervisor-fixture
test-stock-supervisor-fixture: | build
	sh stock_supervisor_fixture.sh

.PHONY: build-stock-launcher-walk-test
build-stock-launcher-walk-test: | build
	sh build_launcher_walk_test.sh

.PHONY: build-stock-launcher-continuous-poll
build-stock-launcher-continuous-poll: | build
	sh build_launcher_walk_test.sh continuous
