import {loadSong, readSong} from './song.js';

const key = 'ribbit.desktop.session.v1';

function restore(api, previous) {
    const {songs, active} = JSON.parse(previous);
    if (![0, 1].includes(active) || !Array.isArray(songs) || songs.length !== 2 ||
        !songs.every(song => song === null || typeof song === 'string'))
        throw Error('Invalid browser session');
    for (const index of [1 - active, active]) {
        if (songs[index] === null && index !== active) continue;
        api.showSong(index);
        if (api.visibleSong() !== index) throw Error('Song switch blocked');
        if (songs[index] !== null) loadSong(api, new TextEncoder().encode(songs[index]));
    }
    return songs;
}

export function recover(api, notice) {
    function warn(message) {
        notice.textContent = message + ' Use Song to download a copy.';
        notice.hidden = false;
    }

    let previous;
    let songs = [null, null];
    try {
        previous = localStorage.getItem(key);
        if (previous !== null) songs = restore(api, previous);
    } catch {
        warn('Could not restore this browser session. Automatic saving is off.');
        return () => {};
    }

    let revision = api.songRevision();
    return function save() {
        const requested = api.saveRequested();
        if (!requested && revision === api.songRevision()) return;
        revision = api.songRevision();
        try {
            if (localStorage.getItem(key) !== previous) {
                warn('Changes not saved. Another tab changed this browser session.');
                return;
            }
            const active = api.visibleSong();
            songs[active] = new TextDecoder('utf-8', {fatal: true}).decode(readSong(api));
            const next = JSON.stringify({active, songs});
            localStorage.setItem(key, next);
            previous = next;
            notice.hidden = true;
            // Preserve the Open confirmation until the user explicitly saves.
            if (requested) api.savedInBrowser();
        } catch {
            warn('Changes not saved. Check available space and browser storage permissions.');
        }
    };
}
