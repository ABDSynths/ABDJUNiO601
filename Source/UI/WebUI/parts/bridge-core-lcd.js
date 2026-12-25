// parts/bridge-core-lcd.js — updateLCD.
// Cargado antes de bridge-core.js (facade). < 200 L.
function updateLCD(text, isTemporary) {
    const lcd = document.getElementById('lcd-text');
    if (!lcd) return;
    if (lcdTimer) clearTimeout(lcdTimer);
    const applyText = (target, str) => {
        if (str.length > 16) {
            target.innerHTML = `<div class="marquee-scroller">${str} &nbsp;&nbsp;&nbsp;&nbsp; ${str}</div>`;
        } else {
            target.innerText = str;
        }
    };
    if (isTemporary) {
        applyText(lcd, text);
        lcd.style.color = "#ff8888";
        lcdTimer = setTimeout(() => {
            applyText(lcd, lastPresetName);
            lcd.style.color = "#ff3c3c";
            lcdTimer = null;
        }, 3000);
    } else {
        lastPresetName = text;
        applyText(lcd, text);
        lcd.style.color = "#ff3c3c";
        if (lcdTimer) {
            clearTimeout(lcdTimer);
            lcdTimer = null;
        }
    }
}
