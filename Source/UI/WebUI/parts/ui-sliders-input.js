// parts/ui-sliders-input.js — setupBender, setupKeyboard, setupMenus, updateSevenSegment.
// Cargado antes de ui-sliders.js (facade). < 200 L.
function setupBender() {
    const stick = document.getElementById('bender-stick');
    const housing = document.getElementById('stick-housing');
    if (!stick || !housing) return;
    housing.addEventListener('pointerdown', (e) => {
        e.preventDefault();
        housing.setPointerCapture(e.pointerId);
        const move = (ev) => {
            const rect = housing.getBoundingClientRect();
            let x = (ev.clientX - rect.left) / rect.width;
            x = Math.max(0, Math.min(1, x));
            stick.style.left = (x * 100) + '%';
            callNative("setParameter", "bender", x);
        };
        move(e);
        const onMove = (ev) => move(ev);
        const onUp = () => {
            housing.removeEventListener('pointermove', onMove);
            housing.removeEventListener('pointerup', onUp);
            stick.style.left = '50%';
            callNative("setParameter", "bender", 0.5);
        };
        housing.addEventListener('pointermove', onMove);
        housing.addEventListener('pointerup', onUp);
    });
}

function setupKeyboard() {
    const bed = document.getElementById('ivory-keys-bed');
    if (!bed) return;
    bed.innerHTML = '';
    const whiteNotes = [];
    for (let i = 0; i < 48; i++) {
        const note = 36 + i;
        const pc = note % 12;
        if (![1, 3, 6, 8, 10].includes(pc)) whiteNotes.push({ note, i });
    }
    const totalWhite = whiteNotes.length;
    whiteNotes.forEach(({ note }, idx) => {
        const k = document.createElement('div');
        k.className = 'key white';
        k.setAttribute('data-note', note);
        k.style.width = (100 / totalWhite) + '%';
        k.addEventListener('pointerdown', (e) => {
            k.setPointerCapture(e.pointerId);
            k.classList.add('pushed');
            callNative("pianoNoteOn", note + (octaveShift * 12), 0.8);
        });
        const release = () => { k.classList.remove('pushed'); callNative("pianoNoteOff", note + (octaveShift * 12)); };
        k.addEventListener('pointerup', release);
        k.addEventListener('pointerleave', release);
        bed.appendChild(k);
        const pc = note % 12;
        if ([0, 2, 5, 7, 9].includes(pc)) {
            const bNote = note + 1;
            const b = document.createElement('div');
            b.className = 'key black';
            b.setAttribute('data-note', bNote);
            b.style.left = (((idx + 0.68) / totalWhite) * 100) + '%';
            b.style.width = (0.7 / totalWhite * 100) + '%';
            b.addEventListener('pointerdown', (e) => {
                b.setPointerCapture(e.pointerId);
                b.classList.add('pushed');
                callNative("pianoNoteOn", bNote + (octaveShift * 12), 0.8);
            });
            const bRel = () => { b.classList.remove('pushed'); callNative("pianoNoteOff", bNote + (octaveShift * 12)); };
            b.addEventListener('pointerup', bRel);
            b.addEventListener('pointerleave', bRel);
            bed.appendChild(b);
        }
    });
}

function setupMenus() {
    document.querySelectorAll('.menu-item').forEach(item => {
        item.addEventListener('pointerdown', (e) => {
            if (e.target.closest('.dropdown')) return;
            e.stopPropagation();
            const dd = item.querySelector('.dropdown');
            if (!dd) return;
            const wasOpen = dd.style.display === 'flex';
            document.querySelectorAll('.dropdown').forEach(d => d.style.display = 'none');
            if (!wasOpen) dd.style.display = 'flex';
        });
    });
    document.addEventListener('pointerdown', (e) => {
        if (!e.target.closest('.menu-item')) document.querySelectorAll('.dropdown').forEach(d => d.style.display = 'none');
    });
}

function updateSevenSegment() {
    const b = document.getElementById('bank-digit');
    const p = document.getElementById('patch-digit');
    if (b) b.innerText = currentBankGlobal;
    if (p) p.innerText = currentPatchGlobal;
}
