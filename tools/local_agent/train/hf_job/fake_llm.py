"""A stand-in for the model server, for dry runs of job.sh without a GPU: it opens the window type the goal names,
reads the screen and finishes. It answers /v1/chat/completions and /health on the port given (default 8000)."""
import json
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
TYPES=["text_editor","life","cube","gradient","orbit","verse","paint","test_pattern"]
class H(BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def do_GET(self):
        self.send_response(200); self.end_headers(); self.wfile.write(b'{"status":"ok"}')
    def do_POST(self):
        b=json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        if "response_format" in b:
            msg={"content":json.dumps({"counts":[],"wants_text":False})}
        else:
            ms=b["messages"]; goal=ms[1]["content"].lower()
            n=sum(1 for m in ms if m["role"]=="assistant")
            t=next((t for t in TYPES if t.replace("_"," ") in goal or t in goal),"life")
            if "game of life" in goal: t="life"
            if "editor" in goal: t="text_editor"
            seq=[("open_window",{"type":t}),("read_screen",{}),("finish_task",{"summary":"done"})]
            name,args=seq[min(n,2)]
            msg={"content":"","tool_calls":[{"id":f"c{n}","type":"function","function":{"name":name,"arguments":json.dumps(args)}}]}
        out=json.dumps({"choices":[{"message":{"role":"assistant",**msg}}]}).encode()
        self.send_response(200); self.send_header("Content-Type","application/json"); self.end_headers(); self.wfile.write(out)
ThreadingHTTPServer(("127.0.0.1",int(sys.argv[1]) if len(sys.argv)>1 else 8000),H).serve_forever()
