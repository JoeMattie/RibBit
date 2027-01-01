function inRange(value, min, max) {
  return Number.isInteger(value) && value >= min && value <= max
}

function validate(project) {
  if (project?.version !== 1) {
    throw new Error('Open a RibBit browser project (.ribweb), version 1.')
  }
  const { name, bpm, tracks, steps, notes } = project
  if (typeof name !== 'string' || !inRange(bpm, 60, 200) ||
      tracks !== 4 || steps !== 16 || !Array.isArray(notes) || notes.length > tracks * steps) {
    throw new Error('Invalid browser project settings or note list.')
  }

  const cells = new Set()
  for (const note of notes) {
    if (!inRange(note?.track, 0, tracks - 1) || !inRange(note.step, 0, steps - 1) ||
        !inRange(note.pitch, 36, 84) || !inRange(note.velocity, 1, 127)) {
      throw new Error('Invalid note position, pitch or velocity.')
    }
    const cell = note.track * steps + note.step
    if (cells.has(cell)) throw new Error('Two notes occupy the same cell.')
    cells.add(cell)
  }
  return project
}

async function accessProject(mode, operation) {
  const db = await new Promise((resolve, reject) => {
    const open = indexedDB.open('ribbit-browser', 1)
    open.onupgradeneeded = () => open.result.createObjectStore('projects')
    open.onerror = () => reject(open.error)
    open.onsuccess = () => resolve(open.result)
  })
  try {
    return new Promise((resolve, reject) => {
      const transaction = db.transaction('projects', mode)
      const request = operation(transaction.objectStore('projects'))
      transaction.oncomplete = () => resolve(request.result)
      transaction.onabort = () => reject(transaction.error ?? new Error('Storage transaction aborted.'))
    })
  } finally {
    db.close()
  }
}

export async function saveProject(project) {
  const snapshot = validate(structuredClone(project))
  await accessProject('readwrite', store => store.put(snapshot, 'current'))
}

export async function loadProject() {
  const saved = await accessProject('readonly', store => store.get('current'))
  return saved === undefined ? null : validate(saved)
}

export async function openProject(file) {
  if (/\.rib$/i.test(file.name)) {
    throw new Error('Desktop .rib files cannot be opened in the browser beta.')
  }
  const bytes = await file.arrayBuffer()
  let project
  try {
    project = JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(bytes))
  } catch {
    throw new Error('This file is not valid browser project JSON.')
  }
  return validate(project)
}

export function downloadProject(project) {
  const data = JSON.stringify(validate(project))
  const link = document.createElement('a')
  const name = project.name.replace(/[^\p{L}\p{N} _-]/gu, '_').trim().slice(0, 60)
  link.download = (name || 'RibBit') + '.ribweb'
  link.href = URL.createObjectURL(new Blob([data], { type: 'application/json' }))
  try {
    link.click()
  } finally {
    setTimeout(() => URL.revokeObjectURL(link.href), 30000)
  }
}
