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
"""Runs a test page in headless Chrome or Chromium and returns its exit code.

Usage: run_in_browser.py <browser> <page.html> [--gtest_filter=... and other test arguments]

Used instead of emrun, which cleans up with `pkill chrome` and so may close the developer's own
browser. This starts a browser with a temporary profile and stops only that one. The page has to be
linked with report_to_runner.js, which posts the output and the exit code back.
"""

import fcntl
import functools
import http.server
import os
import pathlib
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import urllib.parse

TIMEOUT_SECONDS = 60
CLOSE_COMMAND = b'{"id":1,"method":"Browser.close"}\0'


class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        # Browsers only offer SharedArrayBuffer, which -pthread needs, to isolated pages.
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        super().end_headers()

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode("utf-8", "replace")
        if self.path == "/exit":
            self.server.exit_code = int(body)
            self.server.finished.set()
        else:
            print(body, flush=True)
        self.send_response(204)
        self.end_headers()

    def log_message(self, *args):
        pass


def start_browser(command):
    """Returns the process and a pipe that takes DevTools commands.

    Chrome reads them from descriptor 3 and answers on 4. Signals alone are not enough to stop it:
    the sandbox of a snap package refuses them.
    """
    command_read, command_write = os.pipe()
    answer_read, answer_write = os.pipe()

    def connect_pipes():
        # Via copies above 4, because either end may already be number 3 or 4.
        source, target = fcntl.fcntl(command_read, fcntl.F_DUPFD, 10), fcntl.fcntl(answer_write, fcntl.F_DUPFD, 10)
        os.dup2(source, 3)
        os.dup2(target, 4)

    process = subprocess.Popen(command + ["--remote-debugging-pipe"], preexec_fn=connect_pipes, close_fds=False,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    os.close(command_read)
    os.close(answer_write)
    return process, command_write, answer_read


def stop_browser(process, pipe):
    try:
        os.write(pipe, CLOSE_COMMAND)
        process.wait(10)
        return
    except (BrokenPipeError, subprocess.TimeoutExpired):
        pass
    try:
        # The browser and its helpers share the session created above; nothing else is in it.
        os.killpg(process.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    except PermissionError:
        print(f"Could not stop the test browser, process {process.pid}.")


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    browser, page, test_arguments = sys.argv[1], pathlib.Path(sys.argv[2]).resolve(), sys.argv[3:]

    server = http.server.ThreadingHTTPServer(
        ("127.0.0.1", 0), functools.partial(Handler, directory=str(page.parent)))
    server.exit_code = 1
    server.finished = threading.Event()
    threading.Thread(target=server.serve_forever, daemon=True).start()

    query = urllib.parse.urlencode([("arg", argument) for argument in test_arguments])
    url = f"http://127.0.0.1:{server.server_port}/{page.name}?{query}"
    profile = tempfile.mkdtemp(prefix="vnexwin-browser-")
    process, pipe, _ = start_browser(
        [browser, "--headless=new", "--no-sandbox", "--disable-gpu", "--no-first-run",
         "--disable-dev-shm-usage", f"--user-data-dir={profile}", url])
    try:
        if not server.finished.wait(TIMEOUT_SECONDS):
            print(f"The page did not finish within {TIMEOUT_SECONDS} seconds.")
        return server.exit_code
    finally:
        stop_browser(process, pipe)
        shutil.rmtree(profile, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
