import assert from 'node:assert/strict';
import {fullscreenControls} from '../site/instantiate.mjs';

const root = {requestFullscreen() { doc.fullscreenElement = this; }};
const doc = {
    documentElement: root,
    fullscreenEnabled: true,
    exitFullscreen() { this.fullscreenElement = null; }
};
const browser = {document: doc, navigator: {}, matchMedia: () => ({matches: false})};
assert.equal(fullscreenControls({}), null);
const controls = fullscreenControls(browser);
assert(controls);
assert(!fullscreenControls({...browser, navigator: {standalone: true}}));
assert(!fullscreenControls({...browser, matchMedia: query => ({matches: query === '(display-mode: standalone)'})}));
assert(!fullscreenControls({...browser, document: {...doc, fullscreenEnabled: false}}));
assert(!fullscreenControls({...browser, document: {...doc, exitFullscreen: undefined}}));
assert(!fullscreenControls({...browser, document: {...doc, documentElement: {}}}));
await controls.toggle();
assert(controls.active());
await controls.toggle();
assert(!controls.active());
root.requestFullscreen = () => Promise.reject(Error('denied'));
const denied = fullscreenControls(browser);
await denied.toggle();
assert(!denied.active());

doc.webkitFullscreenEnabled = true;
doc.documentElement.webkitRequestFullscreen = () => { doc.webkitFullscreenElement = root; };
doc.webkitExitFullscreen = () => { doc.webkitFullscreenElement = null; };
delete doc.exitFullscreen;
const webkit = fullscreenControls(browser);
assert(!fullscreenControls({...browser, document: {...doc, webkitFullscreenEnabled: false}}));
assert(!fullscreenControls({...browser, document: {...doc, webkitExitFullscreen: undefined}}));
await webkit.toggle();
assert(webkit.active());
await webkit.toggle();
assert(!webkit.active());
