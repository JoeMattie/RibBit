import {readFileSync, writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {setTimeout as delay} from 'node:timers/promises';

import {checkSettings} from './settings.mjs';

const profile = process.argv[2];
const origin = 'http://127.0.0.1:8137' + (process.env.DESKTOP_PATH || '/');
const cases = [{width:960,height:600}, {width:1280,height:800}];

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
async function run(spec, evidence, mode) {
  const {width,height} = spec;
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
  const row = {width,height,mode,errors:[],audio:[]};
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
    await call('Page.bringToFront'); // Fullscreen requires the active tab in headless Chrome.
    row.chrome = (await call('Browser.getVersion')).product;
    for (const domain of ['Page','Runtime','Network','WebAudio']) await call(domain+'.enable');
    await call('Network.setCacheDisabled',{cacheDisabled:true});
    await call('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:false});
    await call('Emulation.setDefaultBackgroundColorOverride',{color:{r:0,g:0,b:0,a:0}});
    await call('Page.addScriptToEvaluateOnNewDocument',{source:`
      window.peak = 0;
      const connect = AudioNode.prototype.connect;
      AudioNode.prototype.connect = function(destination, ...args) {
        const context = this.context;
        if (destination !== context.destination) return connect.call(this, destination, ...args);
        const meter = context.createAnalyser();
        const mute = context.createGain();
        mute.gain.value = 0;
        connect.call(this, meter);
        connect.call(meter, mute);
        connect.call(mute, destination);
        const samples = new Float32Array(meter.fftSize);
        setInterval(() => {
          meter.getFloatTimeDomainData(samples);
          for (const sample of samples) window.peak = Math.max(window.peak, Math.abs(sample));
        }, 35);
        return destination;
      };`});
    // Start each size with an empty song instead of recovering the previous run's edits.
    await call('Storage.clearDataForOrigin',{origin:new URL(origin).origin,storageTypes:'local_storage'});
    if (mode === 'unsupported')
      await call('Page.addScriptToEvaluateOnNewDocument',{source:`
        for (const name of ['fullscreenEnabled','webkitFullscreenEnabled'])
          Object.defineProperty(document, name, {value:false});`});
    if (mode === 'standalone')
      await call('Page.addScriptToEvaluateOnNewDocument',{source:`
        const media = window.matchMedia.bind(window);
        window.matchMedia = query => query === '(display-mode: standalone)' ? media('all') : media(query);`});
    await call('Page.navigate',{url:origin});
    await until(async () => {
      assert.deepEqual(row.errors,[]);
      return evaluate('!!document.querySelector("canvas[data-ready=true]")');
    },'desktop ready');
    const canTap = selector => evaluate(`(() => {
      const link = document.querySelector('${selector}');
      if (!link) return false;
      const box = link.getClientRects()[0];
      return document.elementFromPoint(box.left + box.width/2, box.top + box.height/2) === link;
    })()`);
    assert(await canTap('a[href="#links"]'), 'visible route to Classic and notices');
    await evaluate(`document.querySelector('a[href="#links"]').click()`);
    for (const target of ['./classic/', './NOTICE.txt', './LICENSE.txt', './THIRD-PARTY-NOTICES.txt'])
      assert(await canTap(`footer a[href="${target}"]`), target);
    assert(await canTap('a[href="#screen"]'));
    await evaluate(`document.querySelector('a[href="#screen"]').click()`);
    await until(() => evaluate('scrollY === 0'), 'return to sequencer');
    row.viewport = await evaluate(`(() => {
      const box = document.querySelector('canvas').getBoundingClientRect();
      return [document.documentElement.clientWidth, document.documentElement.clientHeight,
        document.elementFromPoint(box.right-1, box.bottom-1)?.tagName];
    })()`);
    assert.deepEqual(row.viewport,[width,height,'CANVAS']);
    row.assets = await evaluate("performance.getEntriesByType('resource').map(r=>r.name)");
    assert(row.assets.includes(origin + 'grid.wasm'));
    assert(row.assets.every(url=>url.startsWith(origin) && !url.endsWith('.ttc')));
    assert.equal(await evaluate('document.querySelector("footer a").getAttribute("href")'),'./classic/');
    const [left, canvasWidth] = await evaluate(`(() => {
      const canvas = document.querySelector('canvas');
      return [canvas.getBoundingClientRect().left, canvas.width];
    })()`);
    const scale = canvasWidth / 1280;
    const mouse = (type,x,y) => call('Input.dispatchMouseEvent',{
      type,x:left+x*scale,y:y*scale,button:'left',buttons:type==='mouseReleased'?0:1,clickCount:1
    });
    async function picture(stage) {
      const {data} = await call('Page.captureScreenshot',{format:'png'});
      writeFileSync('captures/chrome-'+width+'-'+stage+'.png',Buffer.from(data,'base64'));
    }
    const click = async (x,y) => {
      await mouse('mousePressed',x,y);
      await mouse('mouseReleased',x,y);
    };
    const toggleOptions = () => click(95,47);
    if (mode !== 'browser') {
      await toggleOptions();
      await picture(mode);
      const hasInk = x => evaluate(`document.querySelector('canvas').getContext('2d')
        .getImageData(Math.round(${x*scale}),Math.round(135*${scale}),Math.round(70*${scale}),Math.round(38*${scale}))
        .data.some((value,i) => i%4 === 0 && value > 160)`);
      assert(await hasInk(352), 'Playhead in the open drawer');
      assert(!await hasInk(435), 'no fullscreen button');
      await click(470,154);
      assert(!await evaluate('!!document.fullscreenElement'));
      assert.deepEqual(row.errors,[]);
      return;
    }
    await picture('desktop');
    assert.equal(await evaluate('window.peak'),0);
    const firstTrackY = 198;
    const toolbarY = 142;
    const firstStep = () => evaluate(`document.querySelector('canvas').getContext('2d')
      .getImageData(${Math.round(28*scale)},${Math.round((firstTrackY-7)*scale)},${Math.round(30*scale)},${Math.round(16*scale)})
      .data.join(',')`);
    const empty = await firstStep();
    await mouse('mousePressed',610,766);
    row.peak = await until(()=>evaluate('window.peak'),'piano output');
    await mouse('mouseReleased',610,766);
    const written = await until(async () => {
      const step = await firstStep();
      return step !== empty && step;
    },'written note');
    const fullscreen = () => evaluate('!!document.fullscreenElement');
    // Compare the outer and inner ends of the top left corner, independent of the hover fill.
    const expanding = () => evaluate(`(() => {
      const ctx = document.querySelector('canvas').getContext('2d');
      const ink = (x,y) => ctx.getImageData(Math.floor(x*${scale}),Math.floor(y*${scale}),1,1).data[0];
      return ink(463,138) > ink(467,142);
    })()`);
    await toggleOptions();
    await until(expanding,'fullscreen in Options');
    const enter = async () => {
      await click(470,154);
      await until(async () => await fullscreen() && !await expanding(),'fullscreen and collapse icon');
    };
    await enter();
    await picture('fullscreen');
    await click(470,154);
    await until(async () => !await fullscreen() && await expanding(),'exit button');
    await enter();
    await evaluate('void document.exitFullscreen()');
    await until(async () => !await fullscreen() && await expanding(),'external fullscreen exit');
    await toggleOptions(); // Close the drawer.
    const edited = await until(async () => {
      const step = await firstStep();
      return step !== empty && step;
    },'written note');
    assert.equal(edited,written,'closing Options reveals the written note');
    await evaluate(`window.open = () => null;
      window.prompt = (message, address) => { window.manualAddress = address; }`);
    await toggleOptions();
    await click(470,209);
    assert.equal(await evaluate('window.manualAddress'),'https://github.com/JoeMattie/RibBit/blob/main/docs/manual.md');
    assert.equal(await firstStep(),edited);
    await click(1080,84);
    await until(async () => await firstStep() === empty,'undo after Help');
    await click(610,766);
    const noteAt = x => evaluate(`document.querySelector('canvas').getContext('2d')
      .getImageData(${Math.round((x-10)*scale)},${Math.round((firstTrackY-6)*scale)},${Math.round(20*scale)},${Math.round(12*scale)})
      .data.some((value,i) => i%4 === 0 && value > 180)`);
    await until(()=>noteAt(44),'note at step 1');
    for (const interrupt of ['lostpointercapture','pointercancel','blur','release']) {
      await mouse('mousePressed',44,firstTrackY);
      await mouse('mouseMoved',200,firstTrackY);
      await until(()=>noteAt(200),'drag preview at step 5');
      if (interrupt === 'lostpointercapture')
        await evaluate(`document.querySelector('canvas').releasePointerCapture(1)`);
      if (interrupt === 'pointercancel')
        await evaluate(`document.querySelector('canvas').dispatchEvent(
          new PointerEvent('pointercancel',{pointerId:1,isPrimary:true}))`);
      if (interrupt === 'blur') await evaluate(`document.querySelector('canvas').blur()`);
      await mouse('mouseReleased',interrupt === 'release' ? 239 : 200,firstTrackY);
      if (interrupt !== 'release')
        await until(()=>noteAt(44),interrupt + ' restores step 1');
    }
    await until(()=>noteAt(239),'drop at step 6');
    await click(44,firstTrackY); // Settings checks cursor movement at the start of the grid.
    const mixerRegion = () => evaluate(`document.querySelector('canvas').getContext('2d')
      .getImageData(${Math.round(250*scale)},${Math.round(420*scale)},${Math.round(900*scale)},1)
      .data.join(',')`);
    const grid = await mixerRegion();
    await click(1235,toolbarY);
    await until(async () => await mixerRegion() !== grid,'mixer panel');
    await picture('mixer');
    if (spec === cases.at(-1))
      await checkSettings({call, evaluate, click, picture, scale, until, openOptions:toggleOptions, firstTrackY});
    assert.deepEqual(row.errors,[]);
  } finally {
    ws.close();
    await fetch(cdp+'/json/close/'+page.id);
  }
}
const evidence=[];
for (const spec of cases) for (const mode of ['browser','unsupported','standalone']) {
  try { await run(spec,evidence,mode); }
  catch (e) { evidence.at(-1).failure=String(e); process.exitCode=1; }
  console.log(JSON.stringify(evidence.at(-1)));
  writeFileSync('captures/chrome.json',JSON.stringify(evidence,null,2));
}
