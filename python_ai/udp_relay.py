"""UDP → WebSocket 中继：接收 AI 管线的 UDP 数据，转发给浏览器"""
from __future__ import annotations

import asyncio
import json
import socket
import struct
import threading

import websockets


class UdpRelay:
    def __init__(self, udp_port: int = 12345, ws_port: int = 8765):
        self.udp_port = udp_port
        self.ws_port = ws_port
        self._clients: set = set()
        self._loop: asyncio.AbstractEventLoop | None = None
        self._latest_frame: str | None = None

    def broadcast(self, data: str):
        self._latest_frame = data
        if self._loop is None:
            return
        asyncio.run_coroutine_threadsafe(
            self._do_broadcast(data), self._loop
        )

    async def _do_broadcast(self, data: str):
        if self._clients:
            await asyncio.gather(
                *(c.send(data) for c in self._clients if c.open),
                return_exceptions=True,
            )

    async def _udp_listener(self):
        loop = asyncio.get_running_loop()
        transport, _ = await loop.create_datagram_endpoint(
            lambda: _UdpProtocol(self.broadcast),
            local_addr=("0.0.0.0", self.udp_port),
        )
        print(f"  UDP 监听 :{self.udp_port}")
        await asyncio.Future()

    async def _ws_handler(self, websocket):
        self._clients.add(websocket)
        print(f"  WebSocket 客户端连接: {websocket.remote_address}")
        try:
            # 发送最新帧
            if self._latest_frame:
                await websocket.send(self._latest_frame)
            async for _ in websocket:
                pass  # 不处理客户端消息
        finally:
            self._clients.discard(websocket)
            print("  WebSocket 客户端断开")

    async def _serve(self):
        self._loop = asyncio.get_running_loop()
        async with websockets.serve(self._ws_handler, "0.0.0.0", self.ws_port):
            print(f"  WebSocket 服务 :{self.ws_port}")
            await self._udp_listener()

    def run(self):
        print("🔄 UDP → WebSocket 中继启动")
        asyncio.run(self._serve())


class _UdpProtocol(asyncio.DatagramProtocol):
    def __init__(self, callback):
        self.callback = callback

    def datagram_received(self, data: bytes, _addr):
        try:
            text = data.decode("utf-8")
            # 验证 JSON
            json.loads(text)
            self.callback(text)
        except (json.JSONDecodeError, UnicodeDecodeError):
            pass


def main():
    import sys
    udp_port = int(sys.argv[1]) if len(sys.argv) > 1 else 12345
    ws_port = int(sys.argv[2]) if len(sys.argv) > 2 else 8765
    relay = UdpRelay(udp_port=udp_port, ws_port=ws_port)
    relay.run()


if __name__ == "__main__":
    main()
