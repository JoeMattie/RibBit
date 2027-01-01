import {readFileSync, writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {setTimeout as delay} from 'node:timers/promises';

const profile = process.argv[2];
const origin = 'http://127.0.0.1:8137' + (process.env.GRID_PATH || '/');
const cases = [
  {width:960, height:600, from:148.75, to:30.75, y:33.0938},
  {width:1280, height:800, from:193.75, to:35.75, y:39.3438}
];

async function until(read, description) {
  const end = Date.now() + 15000;
  do {
    const value = await read();
    if (value) return value;
    await delay(50);
  } while (Date.now() < end);
  throw Error('Timeout waiting for ' + description);
}

const port = await until(() => {
  try { return Number(readFileSync(profile+'/DevToolsActivePort','utf8').split('\n')[0]); }
  catch (e) { if (e.code !== 'ENOENT') throw e; }
}, 'isolated Chrome');
const cdp = 'http://127.0.0.1:'+port;
async function run(spec, control, evidence) {
  const {width,height,from,to,y} = spec;
  const page = await (await fetch(cdp+'/json/new?about:blank',{method:'PUT'})).json();
  const ws = new WebSocket(page.webSocketDebuggerUrl);
  const pending = new Map();
  let id = 0;
  const call = (method,params={}) => new Promise((resolve,reject) => {
    const timer = setTimeout(()=>reject(Error(method+' timed out')),20000);
    pending.set(++id, response => {
      clearTimeout(timer);
      if (response.error) reject(Error(JSON.stringify(response.error)));
      else resolve(response.result);
    });
    ws.send(JSON.stringify({id,method,params}));
  });
  const evaluate = async expression => {
    const r = await call('Runtime.evaluate',{expression,returnByValue:true});
    if (r.exceptionDetails) throw Error(r.exceptionDetails.text);
    return r.result.value;
  };
  const row = {width,height,control,errors:[],audio:[]};
  evidence.push(row);
  ws.onmessage = ({data}) => {
    const msg = JSON.parse(data);
    const {method,params} = msg;
    if (msg.id) {
      pending.get(msg.id)(msg);
      pending.delete(msg.id);
    } else if (method === 'Runtime.exceptionThrown')
      row.errors.push(params.exceptionDetails.exception?.description ?? params.exceptionDetails.text);
    else if (method === 'Network.responseReceived' && params.response.status >= 400)
      row.errors.push(params.response.status+' '+params.response.url);
    else if (method === 'Network.loadingFailed') row.errors.push(params.errorText);
    else if (method.startsWith('WebAudio.context')) row.audio.push({method,...params});
  };
  try {
    await new Promise((resolve,reject)=>{ws.onopen=resolve; ws.onerror=reject});
    row.chrome = (await call('Browser.getVersion')).product;
    for (const domain of ['Page','Runtime','Network','WebAudio']) await call(domain+'.enable');
    await call('Network.setCacheDisabled',{cacheDisabled:true});
    await call('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:false});
    await call('Emulation.setDefaultBackgroundColorOverride',{color:{r:0,g:0,b:0,a:0}});
    await call('Page.navigate',{url:origin});
    row.start = await until(async ()=>{
        const t = await evaluate('window.trial');
        assert.deepEqual(row.errors,[]);
        if (t) assert.deepEqual(t.errors,[]);
        return t?.ready && t;
    },'GridArea ready');
    assert.equal(row.start.before,4);
    row.assets = await evaluate("performance.getEntriesByType('resource').map(r=>r.name)");
    assert(row.assets.includes(origin + 'grid.wasm'));
    assert(row.assets.every(url=>url.startsWith(origin) && !url.endsWith('.ttc')));
    row.labelPixels = await evaluate(`(() => {
      const context = document.querySelector('canvas').getContext('2d');
      const {data} = context.getImageData(17, 1, 14, 13);
      return data.filter((value, i) => i % 4 === 1 && value > 90).length;
    })()`);
    assert(row.labelPixels > 0, 'Missing first beat number');
    row.viewport = await evaluate('[innerWidth,innerHeight,devicePixelRatio]');
    assert.deepEqual(row.viewport,[width,height,1]);
    await evaluate(`window.eventsSeen=[];
      for (const type of ['pointerdown','pointermove','pointerup'])
        addEventListener(type,e=>eventsSeen.push([type,e.clientX,e.clientY,e.isTrusted,e.target.tagName]),true)`);
    async function picture(stage) {
      const {data} = await call('Page.captureScreenshot',{format:'png'});
      const png = Buffer.from(data,'base64');
      assert.equal(png.readUInt32BE(16),width);
      assert.equal(png.readUInt32BE(20),height);
      if (!control) writeFileSync('captures/chrome-'+width+'-'+stage+'.png',png);
      return data;
    }
    const before = await picture('before');
    const mouse = (type,x,buttons) => call('Input.dispatchMouseEvent',{
      type,x,y:control?2:y,button:'left',buttons,clickCount:type==='mouseMoved'?0:1
    });
    await mouse('mousePressed',control?2:from,1);
    if (!control) await mouse('mouseMoved',to,1);
    await mouse('mouseReleased',control?2:to,0);
    row.pointer = await evaluate('eventsSeen');
    for (const type of control?['pointerdown','pointerup']:['pointerdown','pointermove','pointerup'])
      assert(row.pointer.some(e=>e[0]===type && e[3] && e[4]==='CANVAS'),type);
    const after = await picture('after');
    if (!control) assert.notEqual(before===after,true,'Grid unchanged');
    await until(async ()=>{
      row.result = await evaluate('window.trial');
      const t = row.result;
      assert.deepEqual(t.errors,[]);
      assert.deepEqual(row.errors,[]);
      return t.frames>=4096 && Number.isFinite(t.peak);
    },'meter');
    const t = row.result;
    assert.equal(t.trusted,true);
    assert.equal(t.after,control?4:0);
    assert(t.rate>0);
    assert(control?t.peak===0:t.peak>0,'unexpected peak');
    const closed = () => row.audio.some(e=>e.context?.contextState==='closed' ||
      e.method==='WebAudio.contextWillBeDestroyed');
    await until(closed,'audio context to close');
    row.closedBeforeTeardown = true;
    assert.deepEqual(row.errors,[]);
  } finally {
    ws.close();
    await fetch(cdp+'/json/close/'+page.id);
  }
}
const evidence=[];
for (const control of [false,true]) for (const spec of cases) {
  try { await run(spec,control,evidence); }
  catch (e) { evidence.at(-1).failure=String(e); process.exitCode=1; }
  console.log(JSON.stringify(evidence.at(-1)));
  writeFileSync('captures/chrome.json',JSON.stringify(evidence,null,2));
}
