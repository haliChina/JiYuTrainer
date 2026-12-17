#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""检查 Release 产物里的中文字符串编码是否正确（防止 CI 在非中文代码页下静默产生乱码）。

用法：
    python tools/verify_release.py [JiYuTrainer.exe 路径]
缺省依次尝试 Release/JiYuTrainer.exe、JiYuTrainer/Release/JiYuTrainer.exe。
"""
import os
import sys


def _ensure_utf8_stdout():
    if hasattr(sys.stdout, "reconfigure"):
        try:
            sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        except Exception:
            pass


def find_exe(argv):
    if len(argv) > 1:
        return argv[1]
    candidates = [
        os.path.join("Release", "JiYuTrainer.exe"),
        os.path.join("JiYuTrainer", "Release", "JiYuTrainer.exe"),
        os.path.join("x86", "Release", "JiYuTrainer.exe"),
    ]
    for path in candidates:
        if os.path.isfile(path):
            return path
    return candidates[0]


def mojibake_utf16(text):
    """模拟“GBK 源码被按 cp1252 解读”后编进二进制的 UTF-16 字符串。"""
    try:
        return text.encode("gbk").decode("cp1252").encode("utf-16le")
    except UnicodeDecodeError:
        return b"\x00" * 0  # 理论上不会发生；返回空串避免误报


def main():
    _ensure_utf8_stdout()
    exe = find_exe(sys.argv)
    if not os.path.isfile(exe):
        print("[FAIL] 找不到产物: %s" % exe)
        return 1

    data = open(exe, "rb").read()
    errors = []
    checks = []

    wide_samples = [
        "已控制极域电子教室",
        "已为您解锁极域电子教室",
        "极域电子教室密码读取失败",
        "系统修复：%s 已放开",
    ]
    for s in wide_samples:
        ok = s.encode("utf-16le") in data
        checks.append(("UTF-16LE 字符串: " + s, ok))
        if not ok:
            errors.append("缺少正确的宽字符串: " + s)

    mojibake_samples = ["已控制极域电子教室", "已为您解锁极域电子教室", "极域电子教室密码读取失败"]
    for s in mojibake_samples:
        bad = mojibake_utf16(s)
        hit = bool(bad) and bad in data
        checks.append(("无 cp1252 乱码: " + s, not hit))
        if hit:
            errors.append("发现乱码宽字符串（源码按 cp1252 编译）: " + s)

    html_samples = [
        ('<meta charset="utf-8" />'.encode("utf-8"), "内嵌 HTML 含 UTF-8 meta"),
        ("系统修复".encode("utf-8"), "内嵌 HTML 为 UTF-8（系统修复）"),
        ("防护".encode("utf-8"), "内嵌 HTML 为 UTF-8（防护）"),
    ]
    for needle, label in html_samples:
        ok = needle in data
        checks.append((label, ok))
        if not ok:
            errors.append("内嵌 HTML 检查失败: " + label)

    print("检查产物: %s (%d 字节)" % (exe, len(data)))
    for label, ok in checks:
        print("  [%s] %s" % ("OK" if ok else "FAIL", label))

    if errors:
        print("\n共 %d 项失败：" % len(errors))
        for e in errors:
            print("  - " + e)
        return 1
    print("\n全部通过：产物中文编码正确。")
    return 0


if __name__ == "__main__":
    sys.exit(main())
