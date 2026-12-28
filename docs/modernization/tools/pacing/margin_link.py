"""A link of a given round trip between a client and a server of this machine: margin_link.py <port> <server's port> <round trip in ms> <jitter in ms>"""
import collections, random, socket, sys, time
port, server, rtt, jitter = int(sys.argv[1]), int(sys.argv[2]), float(sys.argv[3]), float(sys.argv[4])
front, back = (socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in range(2))
front.bind(("127.0.0.1", port)); back.bind(("127.0.0.1", 0))
for s in (front, back):
    s.setblocking(False); s.ioctl(socket.SIO_UDP_CONNRESET, False) if hasattr(socket, "SIO_UDP_CONNRESET") else None
client, queue = None, {0: collections.deque(), 1: collections.deque()}
while True:
    now = time.perf_counter()
    for way, s in ((0, front), (1, back)):
        try:
            data, address = s.recvfrom(65536)
        except (BlockingIOError, ConnectionResetError):
            continue
        if way == 0: client = address
        due = now + rtt / 2000 + abs(random.gauss(0, jitter)) / 1000
        if queue[way]: due = max(due, queue[way][-1][0])
        queue[way].append((due, data))
    if queue[0] and queue[0][0][0] <= now: back.sendto(queue[0].popleft()[1], ("127.0.0.1", server))
    if queue[1] and queue[1][0][0] <= now and client: front.sendto(queue[1].popleft()[1], client)
