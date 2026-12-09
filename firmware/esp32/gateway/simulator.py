"""Offline PFG1 simulator over stdin/stdout; no network or credentials."""
import sys

def serve(source, sink):
    frame = bytearray()
    discard = False
    while True:
        byte = source.read(1)
        if not byte:
            return
        if byte == b'\n':
            if discard:
                reply = b'ERR FRAME\n'
            elif frame == b'HELLO 1':
                reply = b'OK 1\n'
            elif frame.startswith(b'HELLO '):
                reply = b'ERR VERSION\n'
            elif frame == b'STATUS':
                reply = b'STATUS OFFLINE\n'
            else:
                reply = b'ERR COMMAND\n'
            sink.write(reply)
            sink.flush()
            frame.clear()
            discard = False
        elif not discard:
            if len(frame) == 128 or not 32 <= byte[0] <= 126:
                discard = True
            else:
                frame.extend(byte)

if __name__ == '__main__':
    serve(sys.stdin.buffer, sys.stdout.buffer)
