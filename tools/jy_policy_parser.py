#!/usr/bin/env python3

# -*- coding: utf-8 -*-

"""极域电子教室协议离线解析工具。



用途：

  - 解析抓包中还原出的 FPPA 应用白名单文件（文本条目容错提取）

  - 解码 UDP 5512 的 MESS / ANNO 报文关键字段

  - 扫描任意二进制中的极域协议魔数



用法：

  python3 jy_policy_parser.py fppa policy.bin [--json]

  python3 jy_policy_parser.py mess mess.bin [--json]

  python3 jy_policy_parser.py anno anno.bin [--json]

  python3 jy_policy_parser.py magic capture.bin [--json]

  python3 jy_policy_parser.py selftest

  python3 jy_policy_parser.py send-mess --target 192.168.1.10 --feature 3 [--dry-run]

  python3 jy_policy_parser.py replay-fppa policy.bin --target 192.168.1.10 [--dry-run]



说明：

  FPPA 的二进制元数据布局尚未完整逆向，本脚本只保证「按魔数校验 +

  UTF-16LE 文本条目容错提取」，不保证解析出全部字段。

  报文偏移以《极域电子教室网络请求分析报告》的样本为准，不同版本可能有差异。

风险提示：

  send-mess / replay-fppa 会真的向目标主机发送数据包。仅在你拥有、管理或已获
  明确授权的实验设备与网络上使用；不要用于绕过组织的安全管理或影响他人设备。
  两个命令默认只做封包预览（--dry-run），真正发送必须显式加 --confirm。

"""



import argparse

import json

import socket
import struct

import sys
import threading
import time



# ---------------------------------------------------------------------------

# 协议常量（与 JiYuTrainer/JyProtocol.h 保持一致）

# ---------------------------------------------------------------------------



PORTS = {

    "policy_tcp": 4806,

    "control_udp": 5512,

    "probe_udp": 4809,

    "broadcast_udp": 4988,

    "attack_udp_2016": 4705,

}



UDP_MAGICS = {

    b"ANNO", b"MESS", b"NIPQ", b"LDIP", b"TRIP",

    b"QRIP", b"OONC", b"CANC",

}

TCP_MAGICS = {

    b"WORB", b"RMAN", b"CMAN", b"LIFD", b"TRFD", b"BRFD",

    b"SHCO", b"TKPC", b"COMD", b"MCMD", b"HHRF", b"HJRF", b"SPUC",

}

FILE_MAGICS = {b"FPPA"}

ALL_MAGICS = UDP_MAGICS | TCP_MAGICS | FILE_MAGICS



FPPA_PREFIXES = (

    "<SYSTEM>\\",

    "<WINSYSDIR>\\",

    "<WINSYS64DIR>\\",

    "<WINDIR>\\",

    "<TARGET>\\",

)





def _u16le(data, off):

    return struct.unpack_from("<H", data, off)[0]





def _u32le(data, off):

    return struct.unpack_from("<I", data, off)[0]





def _ipv4(data, off):

    return ".".join(str(b) for b in data[off:off + 4])





def detect_magic(data):

    """返回 (偏移, 魔数文本)。UDP 在 0，TCP 4806 在 4（前缀 00 00 01 00）。"""

    for off in (0, 4):

        if len(data) >= off + 4 and data[off:off + 4] in ALL_MAGICS:

            return off, data[off:off + 4].decode("ascii")

    return None, None





# ---------------------------------------------------------------------------

# UTF-16LE 字符串提取

# ---------------------------------------------------------------------------



def _is_text_byte(b):

    return 0x20 <= b <= 0x7E





def extract_utf16le_strings(data, min_chars=3):
    """从二进制里提取 ASCII 范围的 UTF-16LE 字符串。

    同时尝试偶数与奇数两种起始对齐（元数据里的字符串不保证 2 字节对齐），
    合并后按偏移排序。中文等非 ASCII 字符不在此处处理。
    返回 [(偏移, 字符串)]。
    """
    found = []
    for start in (0, 1):
        i = start
        n = len(data)
        while i + 1 < n:
            if data[i + 1] == 0 and _is_text_byte(data[i]):
                j = i
                chars = []
                while j + 1 < n and data[j + 1] == 0 and _is_text_byte(data[j]):
                    chars.append(chr(data[j]))
                    j += 2
                if len(chars) >= min_chars:
                    found.append((i, "".join(chars)))
                    i = j
                    continue
            i += 2
    found.sort(key=lambda item: item[0])
    return found


def classify_entry(text):

    upper = text.upper()

    for prefix in FPPA_PREFIXES:

        if upper.startswith(prefix):

            return prefix

    lower = text.lower()

    if lower.startswith("com.") or lower.startswith("mythware."):

        return "android"

    return "other"





def _looks_like_entry(text):

    if len(text) < 3:

        return False

    if classify_entry(text) != "other":

        return True

    # 无前缀的包名/进程名：含 . 或 \

    return ("." in text or "\\" in text) and " " not in text





# ---------------------------------------------------------------------------

# FPPA 解析

# ---------------------------------------------------------------------------



def parse_fppa(data):

    if not data.startswith(b"FPPA"):

        raise ValueError("不是 FPPA 文件（缺少 FPPA 魔数）")

    version = _u32le(data, 4) if len(data) >= 8 else None

    raw = extract_utf16le_strings(data)

    entries = []

    seen = set()

    for off, text in raw:

        if not _looks_like_entry(text):

            continue

        if text in seen:

            continue

        seen.add(text)

        entries.append({"offset": off, "category": classify_entry(text), "value": text})

    counts = {}

    for e in entries:

        counts[e["category"]] = counts.get(e["category"], 0) + 1

    return {

        "magic": "FPPA",

        "version": version,

        "size": len(data),

        "entries": entries,

        "counts": counts,

    }





# ---------------------------------------------------------------------------

# MESS / ANNO 解码

# ---------------------------------------------------------------------------



def decode_mess(data):

    if not data.startswith(b"MESS"):

        raise ValueError("不是 MESS 报文")

    result = {

        "magic": "MESS",

        "size": len(data),

        "field4": _u32le(data, 4) if len(data) >= 8 else None,

        "field8": _u32le(data, 8) if len(data) >= 12 else None,

        "target_ip": _ipv4(data, 12) if len(data) >= 16 else None,

        "payload_len": _u32le(data, 16) if len(data) >= 20 else None,

        "feature_id": _u32le(data, 32) if len(data) >= 36 else None,

    }

    return result





def decode_anno(data):

    if not data.startswith(b"ANNO"):

        raise ValueError("不是 ANNO 报文")

    result = {

        "magic": "ANNO",

        "size": len(data),

        "field4": _u32le(data, 4) if len(data) >= 8 else None,

        "student_ip": _ipv4(data, 12) if len(data) >= 16 else None,

        "state_offset_40": data[40] if len(data) > 40 else None,

        "state_offset_39": data[39] if len(data) > 39 else None,

    }

    return result





def scan_magics(data):

    found = []

    for off in range(0, max(0, len(data) - 3)):

        chunk = data[off:off + 4]

        if chunk in ALL_MAGICS:

            found.append({"offset": off, "magic": chunk.decode("ascii")})

    return found





# ---------------------------------------------------------------------------

# 自检

# ---------------------------------------------------------------------------



def _utf16le(text):

    return text.encode("utf-16-le")





def _build_fppa():

    entries = [

        "<SYSTEM>\\smss.exe",

        "<SYSTEM>\\winlogon.exe",

        "<WINSYSDIR>\\taskhostw.exe",

        "<WINDIR>\\explorer.exe",

        "<TARGET>\\StudentMain.exe",

        "mythware.classroom.client",

    ]

    blob = b"FPPA" + struct.pack("<I", 1) + b"\x00" * 16

    blob += b"\x00".join(_utf16le(e) for e in entries)

    blob += b"\x00" * 8

    return blob, entries





def _build_mess(feature_id=3, ip="192.168.165.17"):

    buf = bytearray(881)

    buf[0:4] = b"MESS"

    struct.pack_into("<I", buf, 4, 1)

    struct.pack_into("<I", buf, 8, 1)

    buf[12:16] = bytes(int(x) for x in ip.split("."))

    struct.pack_into("<I", buf, 16, 865)

    struct.pack_into("<I", buf, 32, feature_id)

    return bytes(buf)





def _build_anno(state=5, ip="192.168.165.17"):

    buf = bytearray(72)

    buf[0:4] = b"ANNO"

    struct.pack_into("<I", buf, 4, 1)

    buf[12:16] = bytes(int(x) for x in ip.split("."))

    buf[40] = state

    return bytes(buf)





# ---------------------------------------------------------------------------
# 构造与发送（研究用）
# ---------------------------------------------------------------------------

def build_mess(target_ip, feature_id, payload=b""):
    """构造教师端 -> 学生端的 MESS 控制命令（UDP 5512）。

    字段布局见 docs/极域协议参考.md 第三章：
      0   魔数 MESS
      4   字段 A（抓包观察为 1）
      8   字段 B（抓包观察为 1）
      12  目标学生 IP（网络字节序）
      16  payload 长度（抓包样本 865）
      32  feature id（小端）
    样本总长 881 字节，未用字段保持 0。
    """
    buf = bytearray(881)
    buf[0:4] = b"MESS"
    struct.pack_into("<I", buf, 4, 1)
    struct.pack_into("<I", buf, 8, 1)
    buf[12:16] = bytes(int(x) for x in target_ip.split("."))
    struct.pack_into("<I", buf, 16, 865)
    struct.pack_into("<I", buf, 32, int(feature_id))
    if payload:
        if len(payload) > 881 - 36:
            raise ValueError("payload 过长")
        buf[36:36 + len(payload)] = payload
    return bytes(buf)


def _filetime_now():
    # Windows FILETIME：1601-01-01 起的 100ns 计数；Unix 纪元差 11644473600 秒。
    return int((time.time() + 11644473600) * 10000000)


def build_trfd(file_size, filetime=None, flags=0x20):
    """构造 TRFD 文件描述帧（TCP 4806，教师 -> 学生）。

    帧格式：00 00 01 00 + "TRFD" + 小端长度 + 28 字节 payload：
      计数(4，样本为 2) + 8 字节 0 + 文件大小(4) + 标志(4，样本 0x20) + FILETIME(8)
    """
    if filetime is None:
        filetime = _filetime_now()
    payload = (struct.pack("<I", 2) + b"\x00" * 8
               + struct.pack("<I", file_size)
               + struct.pack("<I", flags)
               + struct.pack("<Q", filetime))
    return b"\x00\x00\x01\x00" + b"TRFD" + struct.pack("<I", len(payload)) + payload


def build_brfd(chunk):
    """构造 BRFD 分片帧：00 00 01 00 + "BRFD" + 小端长度 + 数据。

    注意：文档只说明「由若干 BRFD 分片传完整个文件」，分片头部是否还有
    序号/偏移字段尚未确认；这里按「前缀 + 魔数 + 长度 + 数据」的最简形式构造，
    属于推断实现，需用真实抓包核对。
    """
    return b"\x00\x00\x01\x00" + b"BRFD" + struct.pack("<I", len(chunk)) + chunk


def build_worb():
    """构造 WORB 通道握手帧（推断：前缀 + 魔数 + 0 长度）。"""
    return b"\x00\x00\x01\x00" + b"WORB" + struct.pack("<I", 0)


def iter_brfd_frames(data, chunk_size=1024):
    for i in range(0, len(data), chunk_size):
        yield build_brfd(data[i:i + chunk_size])


def send_udp(host, port, payload, timeout=3):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.settimeout(timeout)
        return s.sendto(payload, (host, port))


def send_tcp_frames(host, port, frames, timeout=5):
    sent = 0
    with socket.create_connection((host, port), timeout=timeout) as s:
        for f in frames:
            s.sendall(f)
            sent += len(f)
    return sent


def _parse_frame(frame):
    """把一帧拆成 (magic, payload)，用于自检回读。"""
    if len(frame) < 12 or frame[0:4] != b"\x00\x00\x01\x00":
        raise ValueError("不是 4806 帧格式")
    magic = frame[4:8].decode("ascii", "replace")
    (length,) = struct.unpack_from("<I", frame, 8)
    payload = frame[12:12 + length]
    if len(payload) != length:
        raise ValueError("帧长度字段与实际负载不一致")
    return magic, payload


def selftest():

    ok = True



    blob, expected = _build_fppa()

    parsed = parse_fppa(blob)

    values = [e["value"] for e in parsed["entries"]]

    if values != expected:

        ok = False

        print("FPPA 自检失败：")

        print("  期望:", expected)

        print("  实际:", values)

    else:

        print("FPPA 自检通过：%d 条，分类 %s" % (len(values), parsed["counts"]))



    m = decode_mess(_build_mess(3))

    if m["feature_id"] != 3 or m["target_ip"] != "192.168.165.17" or m["payload_len"] != 865:

        ok = False

        print("MESS 自检失败:", m)

    else:

        print("MESS 自检通过：feature_id=%s target=%s len=%s" % (

            m["feature_id"], m["target_ip"], m["payload_len"]))



    a = decode_anno(_build_anno(5))

    if a["state_offset_40"] != 5 or a["student_ip"] != "192.168.165.17":

        ok = False

        print("ANNO 自检失败:", a)

    else:

        print("ANNO 自检通过：state=%s ip=%s" % (a["state_offset_40"], a["student_ip"]))



    off, magic = detect_magic(b"\x00\x00\x01\x00" + b"CMAN" + b"\x00" * 8)

    if (off, magic) != (4, "CMAN"):

        ok = False

        print("魔数自检失败: offset=%s magic=%s" % (off, magic))

    else:

        print("魔数自检通过：TCP 4806 前缀后识别 CMAN")



    # MESS 构造
    pkt = build_mess("192.168.165.17", 3)
    dec = decode_mess(pkt)
    if (len(pkt) == 881 and dec["target_ip"] == "192.168.165.17"
            and dec["feature_id"] == 3 and dec["payload_len"] == 865):
        print("MESS 构造自检通过：881B feature=3")
    else:
        ok = False
        print("MESS 构造自检失败:", dec)

    # TRFD / BRFD 封包
    trfd = build_trfd(3310, filetime=0x01DCE76B5784098F)
    magic, payload = _parse_frame(trfd)
    if (len(trfd) == 40 and magic == "TRFD" and len(payload) == 28
            and struct.unpack_from("<I", payload, 12)[0] == 3310):
        print("TRFD 构造自检通过：40B size=3310")
    else:
        ok = False
        print("TRFD 构造自检失败: len=%d magic=%s payload=%d" % (len(trfd), magic, len(payload)))

    blob2 = b"FPPA" + bytes(range(256)) * 8
    frames = list(iter_brfd_frames(blob2, 1024))
    rebuilt = b"".join(_parse_frame(f)[1] for f in frames)
    if rebuilt == blob2 and all(_parse_frame(f)[0] == "BRFD" for f in frames):
        print("BRFD 分片自检通过：%d 片重组一致" % len(frames))
    else:
        ok = False
        print("BRFD 分片自检失败：重组不一致")

    # 本地模拟服务器：验证真实 TCP 发送的帧序
    wire_frames = [build_trfd(len(blob2))] + frames
    wire = b"".join(wire_frames)
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.bind(("127.0.0.1", 0))
    srv.listen(1)
    port = srv.getsockname()[1]
    got = []

    def _serve():
        conn, _ = srv.accept()
        buf = b""
        try:
            while len(buf) < len(wire):
                part = conn.recv(65536)
                if not part:
                    break
                buf += part
        finally:
            got.append(buf)
            conn.close()
            srv.close()

    t = threading.Thread(target=_serve)
    t.start()
    try:
        send_tcp_frames("127.0.0.1", port, wire_frames)
        t.join(5)
    except Exception as e:
        ok = False
        print("TCP 重放自检异常:", e)
    if got and got[0] == wire:
        print("TCP 重放自检通过：TRFD + %d 片 BRFD 共 %d 字节" % (len(frames), len(wire)))
    else:
        ok = False
        print("TCP 重放自检失败：收到 %d 字节，期望 %d" % (len(got[0]) if got else -1, len(wire)))

    print("结果:", "全部通过" if ok else "存在失败")

    return 0 if ok else 1





# ---------------------------------------------------------------------------

# CLI

# ---------------------------------------------------------------------------



def _print_fppa(parsed, as_json):

    if as_json:

        print(json.dumps(parsed, ensure_ascii=False, indent=2))

        return

    print("FPPA 策略文件")

    print("  版本字段:", parsed["version"])

    print("  文件大小:", parsed["size"], "字节")

    print("  条目分类:", parsed["counts"])

    print("  条目明细:")

    for e in parsed["entries"]:

        print("    [%s] %s" % (e["category"], e["value"]))





def _print_dict(title, parsed, as_json):

    if as_json:

        print(json.dumps(parsed, ensure_ascii=False, indent=2))

        return

    print(title)

    for k, v in parsed.items():

        print("  %-18s %s" % (k, v))





def _cmd_send_mess(args):
    payload = args.payload.encode("utf-16-le") if args.payload else b""
    pkt = build_mess(args.target, args.feature, payload)
    info = {
        "magic": "MESS",
        "size": len(pkt),
        "target": args.target,
        "port": args.port,
        "feature_id": args.feature,
        "dry_run": bool(args.dry_run or not args.confirm),
    }
    if not args.dry_run and args.confirm:
        info["sent"] = send_udp(args.target, args.port, pkt)
    elif not args.dry_run and not args.confirm:
        info["note"] = "未加 --confirm，仅构造未发送"
    _print_dict("MESS 发送", info, args.json)
    return 0


def _cmd_replay_fppa(args):
    with open(args.file, "rb") as f:
        data = f.read()

    parsed = parse_fppa(data)
    frames = [build_trfd(len(data))] + list(iter_brfd_frames(data, args.chunk))
    if args.handshake:
        frames.insert(0, build_worb())

    info = {
        "magic": "FPPA",
        "file": args.file,
        "entries": len(parsed["entries"]),
        "counts": parsed["counts"],
        "target": args.target,
        "port": args.port,
        "frames": len(frames),
        "bytes": sum(len(f) for f in frames),
        "dry_run": bool(args.dry_run or not args.confirm),
    }
    if not args.dry_run and args.confirm:
        info["sent"] = send_tcp_frames(args.target, args.port, frames)
    elif not args.dry_run and not args.confirm:
        info["note"] = "未加 --confirm，仅构造未发送"
    _print_dict("FPPA 策略重放", info, args.json)
    return 0


def main(argv=None):

    parser = argparse.ArgumentParser(

        description="极域电子教室协议离线解析工具",

        formatter_class=argparse.RawDescriptionHelpFormatter,

        epilog=__doc__,

    )

    sub = parser.add_subparsers(dest="cmd", required=True)



    p = sub.add_parser("fppa", help="解析 FPPA 应用白名单文件")

    p.add_argument("file")

    p.add_argument("--json", action="store_true")



    p = sub.add_parser("mess", help="解码 UDP 5512 MESS 命令")

    p.add_argument("file")

    p.add_argument("--json", action="store_true")



    p = sub.add_parser("anno", help="解码 UDP 5512 ANNO 状态")

    p.add_argument("file")

    p.add_argument("--json", action="store_true")



    p = sub.add_parser("magic", help="扫描二进制中的极域协议魔数")

    p.add_argument("file")

    p.add_argument("--json", action="store_true")



    p = sub.add_parser("send-mess", help="构造并发送 MESS 控制命令（UDP 5512，研究用）")

    p.add_argument("--target", required=True, help="目标 IP")

    p.add_argument("--feature", type=int, default=3, help="feature id（小端，写入偏移 32）")

    p.add_argument("--port", type=int, default=5512)

    p.add_argument("--payload", default=None, help="可选 UTF-16LE 文本 payload")

    p.add_argument("--dry-run", action="store_true", help="只构造不发送（默认）")

    p.add_argument("--confirm", action="store_true", help="确认真实发送")

    p.add_argument("--json", action="store_true")



    p = sub.add_parser("replay-fppa", help="按 TRFD/BRFD 把 FPPA 策略重放给目标（研究用）")

    p.add_argument("file")

    p.add_argument("--target", required=True, help="目标 IP")

    p.add_argument("--port", type=int, default=4806)

    p.add_argument("--chunk", type=int, default=1024, help="BRFD 分片大小")

    p.add_argument("--handshake", action="store_true", help="先发 WORB 握手帧（推断行为）")

    p.add_argument("--dry-run", action="store_true", help="只构造不发送（默认）")

    p.add_argument("--confirm", action="store_true", help="确认真实发送")

    p.add_argument("--json", action="store_true")



    sub.add_parser("selftest", help="运行内置自检")



    args = parser.parse_args(argv)



    if args.cmd == "selftest":

        return selftest()

    if args.cmd == "send-mess":

        return _cmd_send_mess(args)

    if args.cmd == "replay-fppa":

        return _cmd_replay_fppa(args)



    with open(args.file, "rb") as f:

        data = f.read()



    if args.cmd == "fppa":

        _print_fppa(parse_fppa(data), args.json)

    elif args.cmd == "mess":

        _print_dict("MESS 报文", decode_mess(data), args.json)

    elif args.cmd == "anno":

        _print_dict("ANNO 报文", decode_anno(data), args.json)

    elif args.cmd == "magic":

        found = scan_magics(data)

        if args.json:

            print(json.dumps(found, ensure_ascii=False, indent=2))

        else:

            print("发现 %d 个魔数：" % len(found))

            for item in found:

                print("  offset=%-8d %s" % (item["offset"], item["magic"]))

    return 0





def _ensure_utf8_stdout():
    """Windows 控制台默认代码页可能无法编码中文，统一切到 UTF-8。"""
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(encoding="utf-8", errors="replace")
        except Exception:
            pass


if __name__ == "__main__":
    _ensure_utf8_stdout()
    sys.exit(main())
