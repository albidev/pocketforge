"""Host discovery client; transport injected, no VPN or remote execution."""
class GatewayError(Exception):
    pass

class GatewayClient:
    def __init__(self, exchange):
        self.exchange = exchange
        self.ready = False

    def handshake(self):
        self.ready = False
        if self.exchange(b'HELLO 1\n') != b'OK 1\n':
            raise GatewayError('handshake failed')
        self.ready = True

    def status(self):
        if not self.ready:
            raise GatewayError('handshake required')
        try:
            reply = self.exchange(b'STATUS\n')
            if reply == b'STATUS ONLINE\n':
                return True
            if reply == b'STATUS OFFLINE\n':
                return False
            raise GatewayError('invalid status')
        except Exception:
            self.ready = False
            raise
