#!/usr/bin/env python3
"""Запуск на одной машине с прокси: python3 test_proxy.py 10 --port 8080"""
import argparse
import asyncio
from collections import Counter
import math
import os
from statistics import median
import time
import uuid

HOST = "127.0.0.1"
MIB = 1024 * 1024
BLOCK = 64 * 1024


def arguments():
    parser = argparse.ArgumentParser(description="Скорость локального GET-прокси с кэшем (HTTP/1.0)")
    count = parser.add_mutually_exclusive_group()
    count.add_argument("n", nargs="?", type=int, help="число одновременных соединений (по умолчанию 10)")
    count.add_argument("-n", "-c", "--connections", type=int, help="число соединений вместо позиционного аргумента")
    parser.add_argument("-p", "--port", type=int, default=8080, help="порт прокси (8080)")
    parser.add_argument("-s", "--size", type=int, default=4, help="размер файла в МиБ (4)")
    parser.add_argument("--timeout", type=int, default=30, help="таймаут одного запроса в секундах (30)")
    args = parser.parse_args()
    if args.connections is None:
        args.connections = 10 if args.n is None else args.n
    if args.connections < 1 or args.size < 1 or args.timeout < 1:
        parser.error("Число соединений, размер и таймаут должны быть положительными.")
    if not 1 <= args.port <= 65535:
        parser.error("Порт должен быть от 1 до 65535.")
    return args


# Каждый клиент устанавливает отдельное TCP-соединение с прокси.
async def download(port, request, block, size):
    start = time.perf_counter()
    reader, writer = await asyncio.open_connection(HOST, port)
    try:
        writer.write(request)
        await writer.drain()

        first = await reader.readexactly(1)
        first_time = time.perf_counter() - start
        header = first + await reader.readuntil(b"\r\n\r\n")
        status = header.split(b"\r\n", 1)[0].split()
        if len(status) < 2 or status[1] != b"200":
            raise ValueError("HTTP " + (status[1].decode("ascii", "replace") if len(status) > 1 else "?"))

        # Не складываем весь файл в память для каждого клиента.
        for _ in range(size // BLOCK):
            data = await reader.readexactly(BLOCK)
            if data != block:
                raise ValueError("содержимое файла не совпало")
        if await reader.read(1):
            raise ValueError("ответ длиннее ожидаемого")
        return first_time, time.perf_counter() - start
    finally:
        writer.close()


async def main(args):
    size = args.size * MIB
    block = os.urandom(BLOCK)
    path = "/bench-" + uuid.uuid4().hex
    hits = 0

    # Временный HTTP-сервер. Новый путь на каждом запуске исключает старый кэш.
    async def origin(reader, writer):
        nonlocal hits
        try:
            header = await asyncio.wait_for(reader.readuntil(b"\r\n\r\n"), args.timeout)
            if not header.startswith(f"GET {path} ".encode()):
                writer.write(b"HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n")
                return
            hits += 1
            writer.write(f"HTTP/1.0 200 OK\r\nContent-Length: {size}\r\nConnection: close\r\n\r\n".encode())
            for _ in range(size // BLOCK):
                writer.write(block)
                await writer.drain()
        except (OSError, asyncio.IncompleteReadError, asyncio.TimeoutError):
            pass
        finally:
            writer.close()

    server = await asyncio.start_server(origin, HOST, 0)
    async with server:
        host = f"{HOST}:{server.sockets[0].getsockname()[1]}"
        request = (f"GET http://{host}{path} HTTP/1.0\r\n"
                   f"Host: {host}\r\nConnection: close\r\n\r\n").encode()
        print(f"Прокси {HOST}:{args.port} | соединений {args.connections} | {args.size} МиБ на клиента")
        observed = []
        for name in ("Первая загрузка", "Повторная загрузка"):
            before = hits
            jobs = [asyncio.wait_for(download(args.port, request, block, size), args.timeout)
                    for _ in range(args.connections)]
            start = time.perf_counter()
            results = await asyncio.gather(*jobs, return_exceptions=True)
            elapsed = time.perf_counter() - start
            observed.append(hits - before)

            ok = [r for r in results if isinstance(r, tuple)]
            errors = Counter(str(r) or type(r).__name__ for r in results if isinstance(r, Exception))
            print(f"\n{name} | успешно {len(ok)}/{args.connections} | запросов к серверу {hits - before}")
            print(f"  Время всего прогона       {elapsed:.3f} с")
            if ok:
                speed = args.size * len(ok) / elapsed
                print(f"  Суммарная скорость        {speed:.2f} МиБ/с")
                print(f"  Скорость клиента, медиана {median(args.size / t for _, t in ok):.2f} МиБ/с")
                print(f"  До первого байта, медиана {median(t for t, _ in ok)*1000:.2f} мс")
                times = sorted(t for _, t in ok)
                print(f"  Время загрузки, p95       {times[math.ceil(0.95 * len(ok))-1]*1000:.2f} мс")
            if errors:
                for error, count in errors.most_common(5):
                    print(f"  Ошибка ({count}): {error}")
                print("Проверь порт и запуск прокси. Скрипт нужно запускать там же, где работает прокси.")
                return 1

    if observed != [1, 0]:
        print(f"Ожидалось 1 и 0 запросов к серверу. Получено {observed[0]} и {observed[1]}.")
        return 1
    print("\nКэш работает. Сервер отдал файл один раз за оба прогона.")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(asyncio.run(main(arguments())))
    except KeyboardInterrupt:
        raise SystemExit("Тест остановлен.")
