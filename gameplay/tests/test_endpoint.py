"""Exercise the cloud contract locally. Run after build.cmd release, no API key required."""
import json
import os
from pathlib import Path
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, HTTPServer

exe = (Path(sys.argv[1]) if len(sys.argv) > 1 else
       Path(__file__).resolve().parents[2] / "build/windows/gameplay/Release/monologue_test.exe")


class Backend(BaseHTTPRequestHandler):
    def do_POST(self):
        data = self.rfile.read(int(self.headers["Content-Length"]))
        self.server.calls.append((self.path, json.loads(data)))
        self.send_response(302 if self.path == "/redirect" else 200)
        self.send_header("Content-Type", "application/json")
        if self.path == "/redirect":
            self.send_header("Location", "/line")
        self.end_headers()
        self.wfile.write(self.server.response)


def request(url, expected, offline=False):
    env = dict(os.environ, VENDOR_AI_ENDPOINT=url)
    env.pop("VENDOR_AI_OFFLINE", None)
    if offline:
        env["VENDOR_AI_OFFLINE"] = "1"
    result = subprocess.run([exe, "--endpoint"], env=env, capture_output=True, timeout=12)
    assert result.returncode == expected, (result.returncode, result.stderr)
    return result.stdout.decode("utf-8").strip()


def main():
    with HTTPServer(("127.0.0.1", 0), Backend) as server:
        server.calls = []
        line = "底片上还留着那道折痕。"
        server.response = json.dumps({"text": line}).encode()
        worker = threading.Thread(target=server.serve_forever, daemon=True)
        worker.start()
        url = f"http://127.0.0.1:{server.server_port}"
        try:
            assert request(url + "/line", 0) == line
            assert server.calls == [("/line", {
                "chapter": "memories", "motif": "旧照片", "flashlight": False,
                "seed": "我又梦见那张旧照片。", "recent": ["别来见我。", "我恨你。"]
            })]
            request(url + "/redirect", 3)
            server.response = b'{"text":true}'
            request(url + "/invalid", 3)
            request(url + "/line", 2, offline=True)
            request(url + "/line?key=test", 2)
            request("http://example.invalid/line", 2)
            assert len(server.calls) == 3
        finally:
            server.shutdown()
            worker.join()
    print("Backend contract, redirect, invalid response, offline and URL checks passed.")


if __name__ == "__main__":
    main()
