// parts/modals-settings.js — Template HTML del modal de Configuración Global / Calibración.
// Cargado antes de modals.js (facade). < 200 L.
const MODAL_SETTINGS = `
        <div class="settings-container">
            <div class="settings-header">
                <span class="settings-title">SYSTEM SETTINGS</span>
                <button class="close-btn" onclick="hideGlobalSettings()">&times;</button>
            </div>
            <div class="settings-tabs">
                <button class="tab-btn active" onclick="switchTab('general')">GENERAL</button>
                <button class="tab-btn" onclick="switchTab('calibration')">CALIBRATION</button>
                <button class="tab-btn" id="tab-routing" onclick="switchTab('routing')">ROUTING</button>
                <button class="tab-btn" onclick="switchTab('diagnostics')">DIAGNOSTICS</button>
            </div>
            <div class="settings-inner">
                <div id="tab-general" class="settings-content active single-col">
                    <div id="general-params-list" class="service-param-list styled-scroll"></div>
                    <div class="service-section" style="margin-top: 25px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 20px;">
                        <div class="service-cat-header"><span>MIDI / Voice / Pedal / Paths</span></div>
                        <div class="service-param-grid" style="grid-template-columns: 1fr;">
                            <div class="setting-row" style="padding: 10px;">
                                <label>MIDI Channel</label>
                                <select data-param="midiChannel" onchange="updatePref(this)">
                                    <option value="0">1</option>
                                    <option value="0.067">2</option>
                                    <option value="0.133">3</option>
                                    <option value="0.2">4</option>
                                    <option value="0.267">5</option>
                                    <option value="0.333">6</option>
                                    <option value="0.4">7</option>
                                    <option value="0.467">8</option>
                                    <option value="0.533">9</option>
                                    <option value="0.6">10</option>
                                    <option value="0.667">11</option>
                                    <option value="0.733">12</option>
                                    <option value="0.8">13</option>
                                    <option value="0.867">14</option>
                                    <option value="0.933">15</option>
                                    <option value="1.0">16</option>
                                </select>
                                <div class="val-lbl">CH</div>
                            </div>
                            <div class="setting-row" style="padding: 10px;" id="setting-numVoices-row">
                                <label>Voice Count</label>
                                <select data-param="numVoices" onchange="updatePref(this)">
                                    <option value="1">1 (MONO)</option>
                                    <option value="2">2</option>
                                    <option value="4">4</option>
                                    <option value="6">6 (CLASSIC)</option>
                                    <option value="8">8</option>
                                    <option value="12">12</option>
                                    <option value="16">16 (MAX)</option>
                                </select>
                                <div class="val-lbl">VOICES</div>
                            </div>
                            <div class="setting-row" style="padding: 10px;">
                                <label>Bender Range</label>
                                <select data-param="benderRange" onchange="updatePref(this)">
                                    <option value="1">1 SEMI</option>
                                    <option value="2">2 SEMIS</option>
                                    <option value="3">3 SEMIS</option>
                                    <option value="4">4 SEMIS</option>
                                    <option value="7">5th</option>
                                    <option value="12">OCTAVE</option>
                                </select>
                                <div class="val-lbl">BEND</div>
                            </div>
                            <div class="setting-row" style="padding: 10px;">
                                <label>Velocity Sensitivity</label>
                                <input type="range" class="service-slider" data-param="velocitySens" min="0" max="1" step="0.01" value="0.5" oninput="updatePref(this); document.getElementById('val-velocitySens').innerText = Math.round(parseFloat(this.value) * 100) + '%'">
                                <div class="val-lbl" id="val-velocitySens">50%</div>
                            </div>
                            <div class="setting-row" style="padding: 10px;">
                                <label>Invert Sustain Pedal</label>
                                <select data-param="sustainPedalInvert" onchange="updatePref(this)">
                                    <option value="0">OFF (Standard Polarity)</option>
                                    <option value="1">ON (Inverted Polarity)</option>
                                </select>
                                <div class="val-lbl">PEDAL</div>
                            </div>
                            <div class="setting-row" style="padding: 10px;">
                                <label>Preset Library Path</label>
                                <div style="display: flex; gap: 8px; flex: 1; align-items: center;">
                                    <input type="text" id="setting-libraryPath" style="flex: 1; background: #111; border: 1px solid #333; color: #aaa; padding: 8px; border-radius: 4px; font-family: 'Courier New', monospace; font-size: 10px;" placeholder="Documents/ABD JUNiO 601/Presets..." onchange="juce.setLibraryPath(this.value)">
                                    <button class="tuning-btn" onclick="browseLibraryPath()" style="padding: 6px 14px; white-space: nowrap; background: #347; color: #fff;">BROWSE...</button>
                                </div>
                                <div class="val-lbl">PATH</div>
                            </div>
                        </div>
                    </div>
                    <div class="service-section" style="margin-top: 25px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 20px;">
                        <div class="service-cat-header"><span>User Identity</span></div>
                        <div class="service-param-grid" style="grid-template-columns: 1fr;">
                            <div class="service-param-row" style="padding: 10px; display: flex; flex-direction: column; align-items: flex-start;">
                                <label style="font-size: 10px; color: #888; margin-bottom: 5px;">AUTHOR NAME (DEFAULT)</label>
                                <input type="text" id="setting-userName" maxlength="20" placeholder="Your Name..." style="width: 100%; background: #111; border: 1px solid #333; color: #eee; padding: 8px; border-radius: 4px; font-family: 'Inter', sans-serif;">
                            </div>
                        </div>
                    </div>
                    <div class="service-section" style="margin-top: 25px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 20px;">
                        <div class="service-cat-header"><span>Microtuning (SCL)</span></div>
                        <div class="service-param-grid" style="grid-template-columns: 1fr;">
                            <div class="service-param-row" style="padding: 10px;">
                                <div style="display: flex; gap: 10px; width: 100%;">
                                    <button class="tuning-btn" style="flex: 1;" onclick="handleTuningClick('load')">LOAD .SCL</button>
                                    <button class="tuning-btn" style="flex: 1;" onclick="handleTuningClick('reset')">RESET TUNING</button>
                                </div>
                                <div id="tuning-info" style="font-size: 11px; color: #888; text-align: center; margin-top: 8px; font-weight: bold; letter-spacing: 0.5px;">Standard Tuning</div>
                            </div>
                        </div>
                    </div>
                </div>
`;
