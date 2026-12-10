import contextlib
import io
import unittest
from unittest.mock import patch
import setup_cli

class FakePort:
    def __init__(self, chunks):
        self.chunks = iter(chunks)
        self.writes = []

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        return False

    def reset_input_buffer(self):
        pass

    def write(self, data):
        self.writes.append(data)
        return len(data)

    def flush(self):
        pass

    def read_until(self, expected, size):
        return next(self.chunks, b"")

class SetupTest(unittest.TestCase):
    def run_cli(self, port, argv, prompts=(), env=None):
        output = io.StringIO()
        with patch.object(setup_cli.serial, "Serial", return_value=port), \
             patch.dict(setup_cli.os.environ, env or {}, clear=True), \
             patch("builtins.input", side_effect=prompts), \
             patch.object(setup_cli.getpass, "getpass", return_value="example-password"), \
             contextlib.redirect_stdout(output):
            setup_cli.main(argv)
        self.assertNotIn("example-password", output.getvalue())
        self.assertNotIn("example-ssid", output.getvalue())
        return output.getvalue()

    def test_wifi_only_env_and_interleaved_log(self):
        port = FakePort([
            b"OK ", b"1\n", b"CFG DEVELOPMENT\n",
            b"W (42) wifi: diagnostic\r\n", b"OK CONFIG\n",
            b"OK CONFIG\n", b"\x1b[0;32mI (43) wifi: diagnostic\x1b[0m\r\n",
            b"OK CONFIG\n", b"OK REBOOT_REQUIRED\n",
        ])
        result = self.run_cli(port, ["test-port", "--wifi-only"], env={
            "PF_WIFI_SSID": "example-ssid", "PF_WIFI_PASSWORD": "example-password"
        })
        self.assertEqual(port.writes, [
            b"HELLO 1\n", b"CFG MODE\n", b"CFG CANCEL\n",
            b"CFG SSID example-ssid\n", b"CFG PASS example-password\n", b"CFG SAVE\n"
        ])
        self.assertIn("Configuration saved.", result)

    def test_legacy_endpoint_prompts(self):
        port = FakePort([b"OK 1\n", b"CFG DEVELOPMENT\n"] +
                        [b"OK CONFIG\n"] * 5 + [b"OK REBOOT_REQUIRED\n"])
        self.run_cli(port, ["test-port"], ["example-ssid", "100.64.0.1", "443"])
        self.assertEqual(port.writes[-3:], [
            b"CFG IP 100.64.0.1\n", b"CFG PORT 443\n", b"CFG SAVE\n"
        ])

    def test_protected_refuses_before_mutation(self):
        port = FakePort([b"OK 1\n", b"CFG PROTECTED\n"])
        with self.assertRaisesRegex(RuntimeError, "legacy provisioning disabled"):
            self.run_cli(port, ["test-port", "--wifi-only"], ["example-ssid"])
        self.assertEqual(port.writes, [b"HELLO 1\n", b"CFG MODE\n"])

    def test_rejected_configuration_cancels_without_save(self):
        port = FakePort([b"OK 1\n", b"CFG DEVELOPMENT\n", b"OK CONFIG\n",
                         b"ERR CONFIG\n", b"OK CONFIG\n"])
        with self.assertRaisesRegex(RuntimeError, "configuration rejected"):
            self.run_cli(port, ["test-port", "--wifi-only"], ["example-ssid"])
        self.assertEqual(port.writes[-1], b"CFG CANCEL\n")
        self.assertNotIn(b"CFG SAVE\n", port.writes)

    def test_unexpected_response_fails_closed(self):
        port = FakePort([b"unrecognized\n"])
        with self.assertRaisesRegex(RuntimeError, "unexpected response"):
            setup_cli.exchange(port, "HELLO 1")

    def test_timeout_does_not_retry_command(self):
        port = FakePort([b""])
        with patch.object(setup_cli.time, "monotonic", side_effect=[0, 0, 9]):
            with self.assertRaisesRegex(RuntimeError, "response timeout"):
                setup_cli.exchange(port, "HELLO 1")
        self.assertEqual(port.writes, [b"HELLO 1\n"])

if __name__ == "__main__":
    unittest.main()
