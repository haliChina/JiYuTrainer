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



说明：

  FPPA 的二进制元数据布局尚未完整逆向，本脚本只保证「按魔数校验 +

  UTF-16LE 文本条目容错提取」，不保证解析出全部字段。

  报文偏移以《极域电子教室网络请求分析报告》的样本为准，不同版本可能有差异。

"""



import argparse

import json

import struct

import sys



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



    sub.add_parser("selftest", help="运行内置自检")



    args = parser.parse_args(argv)



    if args.cmd == "selftest":

        return selftest()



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
