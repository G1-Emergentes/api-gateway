"""Exercise the compiled gateway over HTTP with independent local services."""
import contextlib
import errno
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


BINARY_MODEL = b"glTF\x00\x01\xff\x00"
EXAMPLE_ID = "9a28cf68-9025-4d18-a8f5-9ec25d857e26"


class Upstream(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def handle_request(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", "0")))
        headers = {}
        status = 200
        if self.path == "/api/v1/auth/me":
            status = 401
            headers["WWW-Authenticate"] = "Bearer"
        elif self.path.endswith("/messages"):
            self.server.message_calls += 1
            time.sleep(1.5)

        if self.path.endswith("/model?variant=ar"):
            payload = BINARY_MODEL
            mime = "model/gltf-binary"
            headers["X-Model-Variant"] = "ar"
        else:
            mime = "application/json"
            payload = json.dumps({
                "service": self.server.name,
                "method": self.command,
                "path": self.path,
                "body": body.hex(),
                "content_type": self.headers.get("Content-Type"),
                "authorization": self.headers.get("Authorization"),
                "request_id": self.headers.get("X-Request-ID"),
                "spoofed_identity": self.headers.get("X-User-Id"),
            }).encode()

        self.send_response(status)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(payload)))
        for name, value in headers.items():
            self.send_header(name, value)
        self.end_headers()
        with contextlib.suppress(BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
            self.wfile.write(payload)

    do_GET = do_POST = do_PUT = do_DELETE = handle_request

    def log_message(self, *args):
        pass


def request(port, path, method="GET", body=None, headers=None):
    client = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
    try:
        client.request(method, path, body, headers or {})
        response = client.getresponse()
        return response.status, dict((k.lower(), v) for k, v in response.getheaders()), response.read()
    finally:
        client.close()


def ready(process, port):
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline and process.poll() is None:
        try:
            status, _, body = request(port, "/health")
            if status == 200 and json.loads(body)["service"] == "mirage-api-gateway":
                return
        except OSError:
            pass
        time.sleep(0.05)
    raise RuntimeError("Gateway failed to start")


def verify_store_documentation(port):
    for path, mime, content in [
        ("/docs", "text/html", b"/swagger"),
        ("/swagger", "text/html", b"/docs/swagger-initializer.js"),
        ("/docs/portal.css", "text/css", b".code-block"),
        ("/docs/portal.js", "javascript", b"navigator.clipboard"),
        ("/docs/swagger-ui-bundle.js", "javascript", b"SwaggerUIBundle"),
        ("/docs/swagger-initializer.js", "javascript", b"/openapi.json"),
    ]:
        status, headers, body = request(port, path)
        assert status == 200 and mime in headers["content-type"] and content in body, path
        assert headers["x-content-type-options"] == "nosniff"

    status, headers, body = request(port, "/openapi.json")
    assert status == 200 and "application/json" in headers["content-type"]
    spec = json.loads(body)
    assert spec["servers"][0]["url"] == "/"

    identifiers = {"storeId": EXAMPLE_ID, "itemId": EXAMPLE_ID, "keyId": EXAMPLE_ID,
                   "sku": "DENIM-001", "code": f"e_{EXAMPLE_ID}_{'a' * 64}"}
    operations = 0
    for path, definition in spec["paths"].items():
        target = "IAM" if path == "/api/v1/auth/login" else "Store"
        for method, operation in definition.items():
            if method == "parameters":
                continue
            auth = {"Authorization": "Bearer example-token"} if operation["security"] else {}
            rendered_path = path.format(**identifiers)
            status, headers, payload = request(port, rendered_path, method.upper(), headers=auth)
            assert status == 200, (method, rendered_path, payload)
            forwarded = json.loads(payload)
            assert forwarded["service"] == target and forwarded["path"] == rendered_path
            assert forwarded["authorization"] == auth.get("Authorization")
            assert forwarded["request_id"] == headers["x-request-id"]
            operations += 1
    assert operations == 12


def verify(port, servers):
    verify_store_documentation(port)
    auth = {"Authorization": "Bearer test-token", "X-User-Id": "untrusted"}
    status, headers, body = request(port, "/api/v1/auth/me", headers=auth)
    identity = json.loads(body)
    assert status == 401 and headers["www-authenticate"] == "Bearer"
    assert identity["service"] == "IAM" and identity["authorization"] == auth["Authorization"]
    assert identity["spoofed_identity"] is None
    assert identity["request_id"] == headers["x-request-id"]

    path = "/api/v1/garments?cursor=A%2BB%2F%3D&tag=a+b&tag=c&empty="
    status, _, body = request(port, path, headers=auth)
    result = json.loads(body)
    assert status == 200 and result["service"] == "Closet" and result["path"] == path

    path = "/api/v1/social/posts?mode=following&q=ropa+de+invierno&before=A%2BB"
    status, headers, body = request(port, path, headers=auth)
    feed = json.loads(body)
    assert status == 200 and feed["service"] == "Social" and feed["path"] == path
    assert feed["authorization"] == auth["Authorization"] and feed["request_id"] == headers["x-request-id"]

    path = "/api/v1/social/posts"
    post = b'{"kind":"PHOTO","caption":"Test","photo":"AAE="}'
    status, _, body = request(port, path, "POST", post, {**auth, "Content-Type": "application/json"})
    assert status == 200 and json.loads(body)["body"] == post.hex()
    status, headers, _ = request(port, path, "PUT", b"{}", auth)
    assert status == 405 and headers["allow"] == "GET, POST"

    path = "/api/v1/outfit-visualizations"
    photo = b'{"person_photo":"placeholder"}'
    status, _, body = request(port, path, "POST", photo, {**auth, "Content-Type": "application/json"})
    assert status == 200 and json.loads(body)["body"] == photo.hex()

    path = "/api/v1/try-on/garments/garment-1/model"
    upload = b"--mirage\r\nContent-Disposition: form-data; name=\"image\"\r\n\r\n\x00\xfe\r\n--mirage--\r\n"
    mime = "multipart/form-data; boundary=mirage"
    status, _, body = request(port, path, "POST", upload, {**auth, "Content-Type": mime})
    result = json.loads(body)
    assert status == 200 and result["service"] == "TryOn"
    assert result["path"] == path and result["content_type"] == mime and result["body"] == upload.hex()
    status, headers, body = request(port, path + "?variant=ar", headers=auth)
    assert status == 200 and headers["x-model-variant"] == "ar"
    assert headers["content-type"] == "model/gltf-binary" and body == BINARY_MODEL

    for path in ["/api/v1/garments-private", "/api/v1/garments/%2e%2e", "/api/v1/try-on/generate",
                 "/docs/LICENSE", "/docs/../main.cpp", "/internal/catalog-import"]:
        status, _, body = request(port, path)
        assert status == 404 and json.loads(body)["error"]["code"] == "ROUTE_NOT_FOUND", path
    status, headers, _ = request(port, "/api/v1/auth/login", "DELETE")
    assert status == 405 and headers["allow"] == "POST"

    status, _, body = request(port, "/api/v1/conversations/chat-1/messages", "POST", b"{}")
    assert status == 504 and json.loads(body)["error"]["code"] == "UPSTREAM_TIMEOUT"
    assert servers["Recommendation"].message_calls == 1
    status, _, body = request(port, "/api/v1/conversations?limit=20")
    assert status == 200 and json.loads(body)["service"] == "Recommendation"

    servers["Recommendation"].shutdown()
    servers["Recommendation"].server_close()
    status, _, body = request(port, "/api/v1/recommendations")
    assert status == 502 and json.loads(body)["error"]["code"] == "UPSTREAM_UNAVAILABLE"
    assert request(port, "/api/v1/garments")[0] == 200


def main(executable):
    services = {"IAM": "IAM", "CLOSET": "Closet", "RECOMMENDATION": "Recommendation",
                "TRYON3D": "TryOn", "SOCIAL": "Social", "STORE": "Store"}
    with contextlib.ExitStack() as stack, tempfile.TemporaryDirectory() as cwd:
        env = os.environ.copy()
        servers = {}
        for name, label in services.items():
            server = ThreadingHTTPServer(("127.0.0.1", 0), Upstream)
            server.name = label
            server.message_calls = 0
            threading.Thread(target=server.serve_forever, daemon=True).start()
            stack.callback(server.server_close)
            stack.callback(server.shutdown)
            env[f"GATEWAY_{name}_ORIGIN"] = f"http://127.0.0.1:{server.server_port}"
            env[f"GATEWAY_{name}_TIMEOUT"] = "3"
            servers[label] = server
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 0))
            port = listener.getsockname()[1]
        env.update(GATEWAY_HOST="127.0.0.1", GATEWAY_PORT=str(port), GATEWAY_RECOMMENDATION_TIMEOUT="1",
                   GATEWAY_TRYON3D_ENABLED="true", GATEWAY_VISUALIZATION_TIMEOUT="3")
        with subprocess.Popen([str(executable)], env=env, cwd=cwd, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True) as gateway:
            try:
                ready(gateway, port)
                verify(port, servers)
            except Exception:
                gateway.terminate()
                print(gateway.communicate(timeout=5)[0])
                raise
            finally:
                if gateway.poll() is None:
                    gateway.terminate()


if __name__ == "__main__":
    try:
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            probe.listen()
            with socket.create_connection(probe.getsockname(), timeout=1):
                pass
    except PermissionError as error:
        if error.errno not in (errno.EACCES, errno.EPERM) and getattr(error, "winerror", None) != 10013:
            raise
        print(f"Loopback HTTP test unavailable: {error}")
        sys.exit(77)
    main(Path(sys.argv[1]).resolve())
