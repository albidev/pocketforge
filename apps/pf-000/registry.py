"""Generate additive registry candidates on host; never modify source SD."""
import re
import xml.etree.ElementTree as ET

CORE = "libemu_pocketforge.so"
CONTENT = "FC/PocketForge.nes"

def fragments(data):
    # Stock files contain multiple top-level elements.
    body = re.sub(rb"^\s*<\?xml[^?]*\?>", b"", data, count=1)
    if b"<!DOCTYPE" in body.upper() or b"<!ENTITY" in body.upper():
        raise ValueError("Unsupported XML declaration")
    return ET.fromstring(b"<registry>" + body + b"</registry>")

def preview(config, filelist):
    c, f = fragments(config), fragments(filelist)
    if any(x.get("file", "").casefold() == CORE.casefold() or x.get("name", "").casefold() == "pocketforge" for x in c.iter("emucore")):
        raise ValueError("Core already registered")
    if any(x.get("name", "").casefold() == CONTENT.casefold() for x in f.iter("file")):
        raise ValueError("Content already mapped")
    def append(data, entry):
        newline = b"\r\n" if b"\r\n" in data else b"\n"
        return data + (b"" if data.endswith(b"\n") else newline) + entry.replace(b"\n", newline) + newline
    return (append(config, b'<core>\n<emucore name="PocketForge" file="libemu_pocketforge.so" />\n<supported_extensions>NES</supported_extensions>\n</core>'),
            append(filelist, b'<file name="FC/PocketForge.nes" core="libemu_pocketforge.so" />'))

def synthetic_nes():
    # Original minimal NROM program: reset disables interrupts and loops.
    prg = bytearray(16384)
    prg[:4] = bytes([0x78, 0x4c, 0x01, 0x80])
    prg[-6:] = bytes([0, 0x80] * 3)
    return b"NES\x1a" + bytes([1, 0]) + bytes(10) + prg
