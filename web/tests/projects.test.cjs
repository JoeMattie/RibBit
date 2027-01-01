// Run with playwright-core 1.65.1 on NODE_PATH and Google Chrome installed.
const assert = require('node:assert/strict')
const { test } = require('node:test')
const { chromium } = require('playwright-core')

const project = {
  version: 1, name: 'Night / 夜', bpm: 60, tracks: 4, steps: 16,
  notes: [
    { track: 0, step: 0, pitch: 36, velocity: 1 },
    { track: 3, step: 15, pitch: 84, velocity: 127 },
  ],
}

test('browser project storage and file exchange', async t => {
  const browser = process.env.CDP_URL
    ? await chromium.connectOverCDP(process.env.CDP_URL)
    : await chromium.launch({ channel: 'chrome', chromiumSandbox: true, args: ['--mute-audio'] })
  t.after(() => browser.close())
  const page = await browser.newPage()
  await page.route('https://ribbit.test/', route =>
    route.fulfill({ contentType: 'text/html', body: '<input type="file">' }))
  await page.route('https://ribbit.test/projects.js', route =>
    route.fulfill({ path: require.resolve('../projects.js') }))
  await page.goto('https://ribbit.test/')
  const load = () => page.evaluate(async () => (await import('./projects.js')).loadProject())
  assert.equal(await load(), null)
  await page.evaluate(async song => {
    const { saveProject } = await import('./projects.js')
    const saved = saveProject(song)
    song.notes.length = 0
    await saved
  }, project)
  await page.reload()
  assert.deepEqual(await load(), project)

  const download = page.waitForEvent('download')
  await page.evaluate(async () => {
    const { downloadProject, loadProject } = await import('./projects.js')
    downloadProject(await loadProject())
  })
  const file = await download
  assert.match(file.suggestedFilename(), /^[^/\\]+\.ribweb$/)
  await page.locator('input').setInputFiles(await file.path())
  const reopened = await page.evaluate(async () =>
    (await import('./projects.js')).openProject(document.querySelector('input').files[0]))
  assert.deepEqual(reopened, project)

  const note = project.notes[0]
  for (const change of [
    { version: 2 }, { name: null }, { bpm: 59 }, { bpm: 201 }, { bpm: 80.5 },
    { tracks: 5 }, { steps: 32 }, { notes: null }, { notes: [note, note] },
    ...[{ track: -1 }, { track: 4 }, { step: 16 }, { step: 1.2 }, { pitch: 35 },
      { pitch: 85 }, { velocity: 0 }, { velocity: 128 }, { velocity: '1' }]
      .map(fields => ({ notes: [{ ...note, ...fields }] })),
  ]) {
    const invalid = { ...project, ...change }
    await assert.rejects(page.evaluate(async song =>
      (await import('./projects.js')).saveProject(song), invalid))
    await assert.rejects(page.evaluate(async song =>
      (await import('./projects.js')).openProject(new File([JSON.stringify(song)], 'bad.ribweb')), invalid))
  }
  await assert.rejects(page.evaluate(async () =>
    (await import('./projects.js')).openProject(new File(['{'], 'broken.ribweb'))))
  await assert.rejects(page.evaluate(async song =>
    (await import('./projects.js')).openProject(new File([JSON.stringify(song)], 'desktop.rib')), project))
  await assert.rejects(page.evaluate(async song => {
    const bytes = new TextEncoder().encode(JSON.stringify(song))
    bytes[bytes.indexOf('N'.charCodeAt(0))] = 255
    return (await import('./projects.js')).openProject(new File([bytes], 'corrupt.ribweb'))
  }, project))
  assert.deepEqual(await load(), project)

  const empty = { ...project, bpm: 200, notes: [] }
  await page.evaluate(() => {
    const put = IDBObjectStore.prototype.put
    IDBObjectStore.prototype.put = function (...args) {
      const request = put.apply(this, args)
      request.onsuccess = () => this.transaction.abort()
      return request
    }
  })
  const save = song => page.evaluate(async value => (await import('./projects.js')).saveProject(value), song)
  await assert.rejects(save(empty))
  await page.reload()
  assert.deepEqual(await load(), project)
  await save(empty)
  assert.deepEqual(await load(), empty)
})
