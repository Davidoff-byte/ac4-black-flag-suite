"""Pictures for the in-game library: serves thumbs.js + catalog.txt to a Map Studio page (port 8748) and saves the
pictures it renders into MapCreator/pics/<hexid>.png.  usage: thumbserve.py <MapCreator dir>  (port 8749)"""
import base64, http.server, os, sys
root = sys.argv[1]; here = os.path.dirname(os.path.abspath(__file__))
class H(http.server.BaseHTTPRequestHandler):
    def _h(self, code, ctype='text/plain'):
        self.send_response(code); self.send_header('Access-Control-Allow-Origin', '*'); self.send_header('Content-Type', ctype); self.end_headers()
    def do_GET(self):
        p = {'/thumbs.js': (os.path.join(here, 'thumbs.js'), 'text/javascript'), '/catalog.txt': (os.path.join(root, 'catalog.txt'), 'text/plain'), '/life.txt': (os.path.join(root, 'life.txt'), 'text/plain'),
             '/buildings.json': (os.path.join(root, 'buildings.json'), 'application/json'), '/have': (None, 'text/plain')}.get(self.path.split('?')[0])
        if not p: return self._h(404)
        self._h(200, p[1])
        if p[0]: self.wfile.write(open(p[0], 'rb').read())
        else: self.wfile.write('\n'.join(f[:-4] for f in os.listdir(os.path.join(root, 'pics'))).encode())
    def do_POST(self):
        b = self.rfile.read(int(self.headers['Content-Length'])).decode()
        if self.path == '/sil':
            name, data = b.split(' ', 1); os.makedirs(os.path.join(root, 'sil'), exist_ok=True)
            if all(c in '0123456789ABCDEF' for c in name): open(os.path.join(root, 'sil', name + '.bin'), 'wb').write(base64.b64decode(data))
            return self._h(200)
        if self.path == '/box':
            open(os.path.join(root, 'boxes.txt'), 'a').write(b.strip() + '\n'); return self._h(200)
        if self.path == '/radius':
            open(os.path.join(root, 'radii.txt'), 'a').write(b.strip() + '\n'); return self._h(200)
        name, data = b.split(' ', 1)
        if not all(c in '0123456789ABCDEF' for c in name): return self._h(400)
        open(os.path.join(root, 'pics', name + '.png'), 'wb').write(base64.b64decode(data.split(',', 1)[1]))
        self._h(200)
    def log_message(self, *a): pass
http.server.ThreadingHTTPServer(('127.0.0.1', 8749), H).serve_forever()
