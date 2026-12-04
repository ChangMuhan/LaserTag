"""Host-only TCP target simulator. No real optical sensing. Python 3 stdlib."""
import argparse
import socket
import struct
import time


def frame(kind, payload):
    prefix = bytes((0xAA, kind, len(payload)))
    return prefix + bytes((~sum(prefix + payload) & 255,)) + payload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', type=int, default=8080)
    parser.add_argument('--session', type=int, default=1)
    parser.add_argument('--shots', type=int, default=4)
    args = parser.parse_args()
    if not 1 <= args.session <= 65535 or args.shots < 1:
        parser.error('session must be 1..65535; shots must be positive')
    with socket.socket() as server:
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind(('0.0.0.0', args.port))
        server.listen(1)
        print('Listening; configure gun to join PC router and use PC IPv4 address.')
        conn, address = server.accept()
        with conn:
            print('Gun connected:', address)
            conn.settimeout(0.05)
            buf = bytearray()
            cache = {}
            pending = None
            reset_acked = False
            reset_at = heartbeat_at = stop_at = 0.0
            stop_acked = False
            stopped = False
            while True:
                now = time.monotonic()
                if not reset_acked and now-reset_at >= 1:
                    conn.sendall(frame(3, struct.pack('<H', args.session)))
                    reset_at = now
                if now-heartbeat_at >= 1:
                    conn.sendall(frame(5, struct.pack('<I', int(now*1000)&0xFFFFFFFF)))
                    heartbeat_at = now
                if pending and pending[1] is not None and now >= pending[1]:
                    sid = pending[0]
                    result = frame(2, struct.pack('<HHBH', args.session, sid, 1, len(cache)+1))
                    cache[sid] = result
                    conn.sendall(result)
                    pending = None
                    print('Simulated HIT', sid)
                    if len(cache) >= args.shots:
                        stopped = True
                if stopped and not stop_acked and now-stop_at >= 0.5:
                    conn.sendall(frame(7, struct.pack('<HB', args.session, 1)))
                    stop_at = now
                try:
                    data = conn.recv(4096)
                    if not data:
                        break
                    buf.extend(data)
                except socket.timeout:
                    continue
                while len(buf) >= 4:
                    if buf[0] != 0xAA or buf[2] > 60:
                        del buf[0]
                        continue
                    size = 4+buf[2]
                    if len(buf) < size:
                        break
                    msg = bytes(buf[:size]); del buf[:size]
                    if (sum(msg)-msg[3]+msg[3]) & 255 != 255:
                        continue
                    kind, payload = msg[1], msg[4:]
                    if kind == 6 and len(payload) == 3:
                        ack_type, ack_id = struct.unpack('<BH', payload)
                        if ack_type == 3 and ack_id == args.session:
                            reset_acked = True
                        if ack_type == 7 and ack_id == args.session:
                            stop_acked = True
                    elif kind == 0 and len(payload) == 4 and reset_acked and not stopped:
                        session, sid = struct.unpack('<HH', payload)
                        if session != args.session:
                            continue
                        if sid in cache:
                            conn.sendall(cache[sid])
                        elif pending is None:
                            conn.sendall(frame(1, payload))
                            pending = (sid, None)
                        elif pending[0] == sid:
                            conn.sendall(frame(1, payload))
                    elif kind == 9 and len(payload) == 4:
                        session, sid = struct.unpack('<HH', payload)
                        if session != args.session:
                            continue
                        if sid in cache:
                            conn.sendall(cache[sid])
                        elif pending and pending[0] == sid and pending[1] is None:
                            pending = (sid, now+0.2)


if __name__ == '__main__':
    main()
