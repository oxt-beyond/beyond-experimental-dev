# git's own http-backend behind TLS and HTTP/2 or 1.1; request number STALL
# gets nothing (mode head), or its headers and nothing more (mode body), or the
# first part of its body (mode part)
import sys,os; 0
import asyncio,ssl,subprocess
from h2.connection import H2Connection
from h2.config import H2Configuration
from h2 import events as ev
PROTO,STALL,MODE,PORTF=sys.argv[1],int(sys.argv[2]),sys.argv[3],sys.argv[4]
count=0; conns=0
def backend(method,path,h,body):
    p,_,q=path.partition('?')
    env=dict(PATH=os.environ['PATH'],GIT_PROJECT_ROOT=''+os.environ['STALL']+'',GIT_HTTP_EXPORT_ALL='1',PATH_INFO=p,QUERY_STRING=q,REQUEST_METHOD=method,CONTENT_TYPE=h.get('content-type',''),HTTP_CONTENT_ENCODING=h.get('content-encoding',''),GIT_PROTOCOL=h.get('git-protocol',''),REMOTE_ADDR='127.0.0.1',GIT_CONFIG_COUNT='1',GIT_CONFIG_KEY_0='safe.directory',GIT_CONFIG_VALUE_0='*',CONTENT_LENGTH=str(len(body)))
    r=subprocess.run(['git','http-backend'],input=body,capture_output=True,env=env).stdout
    hd,_,b=r.partition(b'\r\n\r\n')
    hs=[tuple(x.decode().split(': ',1)) for x in hd.split(b'\r\n')]
    st='200'; out=[]
    for k,v in hs:
        if k.lower()=='status': st=v.split()[0]
        else: out.append((k.lower(),v))
    return st,out,b
def log(*a): print(*a,file=sys.stderr,flush=True)
async def reply(method,path,h,body,head,data):
    global count; count+=1; n=count
    log('request',n,method,path,'conn',conns)
    st,hs,b=await asyncio.to_thread(backend,method,path,h,body)
    if n==STALL and MODE=='head': log('stalls'); return
    if n==STALL and MODE=='429': await head('429',[('retry-after','20')]); await data(b'slow down',True); return
    await head(st,hs)
    if n==STALL and MODE=='body': log('stalls'); return
    if n==STALL and MODE=='part': await data(b[:200],False); log('stalls'); return
    await data(b,True)
async def h1(r,w):
    while True:
        l=await r.readline()
        if not l: return
        m,p,_=l.decode().split(); h={}
        while True:
            l=(await r.readline()).strip().decode()
            if not l: break
            k,v=l.split(':',1); h[k.lower()]=v.strip()
        if h.get('expect'): w.write(b'HTTP/1.1 100 Continue\r\n\r\n')
        if h.get('transfer-encoding')=='chunked':
            body=b''
            while True:
                n=int(await r.readline(),16); body+=await r.readexactly(n); await r.readline()
                if not n: break
        else: body=await r.readexactly(int(h.get('content-length',0)))
        async def head(st,hs): w.write(('HTTP/1.1 %s X\r\n'%st+''.join('%s: %s\r\n'%x for x in hs)+'transfer-encoding: chunked\r\n\r\n').encode())
        async def data(b,end):
            if b: w.write(b'%x\r\n'%len(b)+b+b'\r\n')
            if end: w.write(b'0\r\n\r\n')
        await reply(m,p,h,body,head,data)
async def h2(r,w):
    c=H2Connection(H2Configuration(client_side=False,header_encoding='utf-8')); c.initiate_connection(); w.write(c.data_to_send())
    req={}; win=asyncio.Event()
    async def go(sid):
        h,body=req[sid]
        async def head(st,hs): c.send_headers(sid,[(':status',st)]+hs); w.write(c.data_to_send())
        async def data(b,end):
            while b:
                n=min(c.local_flow_control_window(sid),c.max_outbound_frame_size,len(b))
                if n<=0: win.clear(); await win.wait(); continue
                c.send_data(sid,b[:n]); b=b[n:]; w.write(c.data_to_send()); await w.drain()
            if end: c.end_stream(sid); w.write(c.data_to_send())
        await reply(h[':method'],h[':path'],h,bytes(body),head,data)
    while True:
        d=await r.read(65536)
        if not d: return
        for e in c.receive_data(d):
            if isinstance(e,ev.RequestReceived): req[e.stream_id]=(dict(e.headers),bytearray())
            elif isinstance(e,ev.DataReceived): req[e.stream_id][1].extend(e.data); c.acknowledge_received_data(e.flow_controlled_length,e.stream_id)
            elif isinstance(e,ev.StreamEnded): asyncio.create_task(go(e.stream_id))
            elif isinstance(e,ev.WindowUpdated): win.set()
        w.write(c.data_to_send())
async def conn(r,w):
    global conns; conns+=1
    p=w.get_extra_info('ssl_object').selected_alpn_protocol()
    log('connection',conns,p)
    try: await (h2 if p=='h2' else h1)(r,w)
    except Exception as x: log('end',repr(x)[:80])
async def main():
    s=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); s.load_cert_chain(''+os.environ['STALL']+'/cert.pem',''+os.environ['STALL']+'/key.pem'); s.set_alpn_protocols(['h2','http/1.1'] if PROTO=='h2' else ['http/1.1'])
    v=await asyncio.start_server(conn,'127.0.0.1',0,ssl=s)
    open(PORTF,'w').write(str(v.sockets[0].getsockname()[1])); await v.serve_forever()
asyncio.run(main())
