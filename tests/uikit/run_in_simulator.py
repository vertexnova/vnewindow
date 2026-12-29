#!/usr/bin/env python3
# ----------------------------------------------------------------------
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
# ----------------------------------------------------------------------
"""Runs a test bundle in the iOS Simulator and returns its exit code.

Usage: run_in_simulator.py <device|auto> <bundle.app> <bundle-id> [--spawn] [test arguments]

Without --spawn the bundle is installed and launched as an app. A UIKit app cannot hand back an exit code, so the
test host prints VNE_XWIN_TEST_EXIT=<code> and that line is read here; no line, as after a crash, is a failure.
With --spawn the executable inside the bundle runs as a plain process, which gives its exit code (for the tests
that need no UIKit application). <device> is a simulator name or UDID, or "auto" for a booted iPhone, else the
first available one. The simulator stays booted afterwards, as booting takes longer than most test runs.
"""

import json
import plistlib
import subprocess
import sys
import threading
from pathlib import Path

TIMEOUT_SECONDS = 180
EXIT_MARKER = "VNE_XWIN_TEST_EXIT="


def simctl(*arguments, **options):
    return subprocess.run(["xcrun", "simctl", *arguments], text=True, **options)


def find_device(wanted):
    devices = json.loads(simctl("list", "devices", "available", "-j", capture_output=True).stdout)["devices"]
    candidates = [(runtime, device) for runtime, group in sorted(devices.items(), reverse=True)
                  if "iOS" in runtime for device in group]
    for runtime, device in candidates:
        if wanted in (device["udid"], device["name"]):
            return device
    if wanted == "auto":
        iphones = [device for _, device in candidates if device["name"].startswith("iPhone")]
        booted = [device for device in iphones if device["state"] == "Booted"]
        if booted or iphones:
            return (booted or iphones)[0]
    return None


def run_app(device, bundle, bundle_id, arguments):
    udid = device["udid"]
    if simctl("install", udid, str(bundle)).returncode != 0:
        print("Could not install " + str(bundle))
        return 1
    exit_code = None
    process = subprocess.Popen(
        ["xcrun", "simctl", "launch", "--console", "--terminate-running-process", udid, bundle_id, *arguments],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    timer = threading.Timer(TIMEOUT_SECONDS, process.kill)
    timer.start()
    try:
        for line in process.stdout:
            if line.startswith(EXIT_MARKER):
                exit_code = int(line[len(EXIT_MARKER):])
            else:
                print(line, end="", flush=True)
        process.wait()
    finally:
        timer.cancel()
        simctl("terminate", udid, bundle_id, capture_output=True)
        simctl("uninstall", udid, bundle_id, capture_output=True)
    if exit_code is None:
        print("The test app ended without reporting a result (crash, or no answer within "
              f"{TIMEOUT_SECONDS} seconds).")
        return 1
    return exit_code


def run_executable(device, bundle, arguments):
    info = plistlib.loads((bundle / "Info.plist").read_bytes())
    try:
        return simctl("spawn", device["udid"], str(bundle / info["CFBundleExecutable"]), *arguments,
                      timeout=TIMEOUT_SECONDS).returncode
    except subprocess.TimeoutExpired:
        print(f"The tests did not finish within {TIMEOUT_SECONDS} seconds.")
        return 1


def main():
    arguments = sys.argv[1:]
    if len(arguments) < 3:
        print(__doc__)
        return 2
    wanted, bundle, bundle_id, rest = arguments[0], Path(arguments[1]).resolve(), arguments[2], arguments[3:]
    spawn = "--spawn" in rest
    rest = [argument for argument in rest if argument != "--spawn"]
    device = find_device(wanted)
    if device is None:
        print(f"No iOS simulator matches '{wanted}'.")
        return 1
    if device["state"] != "Booted":
        simctl("boot", device["udid"])
    simctl("bootstatus", device["udid"], "-b", capture_output=True)
    return run_executable(device, bundle, rest) if spawn else run_app(device, bundle, bundle_id, rest)


if __name__ == "__main__":
    sys.exit(main())
