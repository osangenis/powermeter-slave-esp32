#!/usr/bin/env python3
"""Generate secrets.h from the repo's .env file. Run by CMake at configure time."""
import os
import sys

MAX_NETWORKS = 8


def parse_env(path):
    values = {}
    if not os.path.exists(path):
        return values
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line.strip() or line.lstrip().startswith("#") or "=" not in line:
                continue
            key, value = line.split("=", 1)
            values[key.strip()] = value.strip()
    return values


def c_string(value):
    escaped = value.replace("\\", "\\\\").replace('"', '\\"')
    return '"' + escaped + '"'


def main():
    env_path, out_path = sys.argv[1], sys.argv[2]
    env = parse_env(env_path)

    networks = []
    for n in range(1, MAX_NETWORKS + 1):
        ssid = env.get("WIFI_%d_SSID" % n, "")
        if ssid:
            networks.append((ssid, env.get("WIFI_%d_PASSWORD" % n, "")))

    lines = [
        "/* Generated from .env by gen_secrets.py - do not edit, do not commit. */",
        "#pragma once",
        "",
        "#define SECRET_WIFI_NETWORK_COUNT %d" % len(networks),
        "#define SECRET_WIFI_NETWORKS " + " ".join(
            "{ %s, %s }," % (c_string(ssid), c_string(password)) for ssid, password in networks),
        "#define SECRET_DEMO_SERVER_URL " + c_string(env.get("DEMO_SERVER_URL", "")),
        "#define SECRET_WALLBOX_USER " + c_string(env.get("WALLBOX_USER", "")),
        "#define SECRET_WALLBOX_PASSWORD " + c_string(env.get("WALLBOX_PASSWORD", "")),
        "",
    ]
    content = "\n".join(lines)

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    if os.path.exists(out_path):
        with open(out_path, encoding="utf-8") as f:
            if f.read() == content:
                return
    with open(out_path, "w", encoding="utf-8") as f:
        f.write(content)


if __name__ == "__main__":
    main()
