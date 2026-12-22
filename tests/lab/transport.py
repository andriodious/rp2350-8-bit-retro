"""Test driver framing and cleanup without a board or network."""
import io, json, sys, tempfile, unittest, zlib
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from presto_lab import Lab, FRAME, save_png

pixels = b'\x00\xf8\xe0\x07\x1f\x00' * (FRAME//6)
stats = b'{"machine":"a3000","speed":100,"v":1}'


class Port(io.BytesIO):
    def write(self, request):
        self.last = request
    def read(self,n):
        return super().read(min(127,n))


class FakeHTTP:
    def __init__(self,*args,**kwargs):
        pass
    def request(self,method,path,body,headers):
        assert (method,path)==('POST','/api/lab')
        assert body.startswith(b'a'*32+b' ')
        op = body[33:]
        self.data = pixels if op==b'shot' else stats if op==b'stats' else b'{"ok":true}'
        self.status=400 if op==b'key 255 1' else 200
    def getresponse(self):
        return self
    def getheader(self,name):
        return str(len(self.data))
    def read(self,n):
        return self.data[:n]
    def close(self):
        pass


class Test(unittest.TestCase):
    def setUp(self):
        self.lab=Lab.__new__(Lab)
    def test_usb(self):
        self.lab.usb = Port(b'END A3000\nLAB '+stats+b'\r\nSHOT 480 480\r\n'+pixels)
        self.assertEqual(self.lab.request('stats')['speed'],100)
        self.assertEqual(self.lab.request('shot'),pixels)
        self.lab.usb = Port(b'SHOT 480 480\nabc')
        with self.assertRaises(ValueError): self.lab.request('shot')
        self.lab.usb = Port(b'LAB OK\nLAB ERR\nLAB OK\n')
        with self.assertRaises(RuntimeError): self.lab.run(['key 4 1','joy 0 0 1'])
        self.assertEqual(self.lab.usb.last,b'!lab release\n')
        with self.assertRaises(ValueError): self.lab.request('stats\n!bootsel')
    @patch('http.client.HTTPConnection',FakeHTTP)
    def test_http(self):
        with tempfile.TemporaryDirectory() as d:
            key=Path(d)/'key'
            key.write_text('a'*32)
            board=Lab(host='127.0.0.1',token=key)
            self.assertEqual(board.request('shot'),pixels)
            self.assertEqual(board.request('stats'),json.loads(stats))
            with self.assertRaises(RuntimeError): board.run(['expect beeb','mouse 1 0 1'])
            with self.assertRaises(RuntimeError): board.request('key 255 1')
            board.run(['expect a3000','mouse 2 3 1','joy 12000 0 0','release'])
    def test_png(self):
        with tempfile.TemporaryDirectory() as d:
            png=Path(d)/'test.png'
            save_png(png,pixels)
            data=png.read_bytes()
            self.assertEqual(zlib.decompress(data[data.index(b'IDAT')+4:]),
                (b'\x00'+b'\xff\x00\x00\x00\xff\x00\x00\x00\xff'*160)*480)
            with self.assertRaises(FileExistsError): save_png(png,pixels)

if __name__=='__main__':unittest.main()
