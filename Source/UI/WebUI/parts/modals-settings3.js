// parts/modals-settings3.js — Modal Configuración: pestañas Routing, Diagnostics, footer.
// Cargado antes de modals.js (facade). < 200 L.
const MODAL_SETTINGS3 = `
                <!-- TAB 3: ROUTING -->
                <div id="tab-routing" class="settings-content single-col">
                    <div class="service-section">
                        <div class="service-section-title">Engine Section Model Routing</div>
                        <div class="setting-row">
                            <label>DCO Model</label>
                            <select data-param="modelDCO" onchange="updatePref(this)">
                                <option value="0">Juno-6 (Classic Continuous DCO)</option>
                                <option value="0.5">Juno-60 (Standard DCO)</option>
                                <option value="1">Juno-106 (Hybrid DCO / Quartz Clock)</option>
                            </select>
                            <div class="val-lbl">DCO</div>
                        </div>
                        <div class="setting-row">
                            <label>HPF Model</label>
                            <select data-param="modelHPF" onchange="updatePref(this)">
                                <option value="0">Juno-6 (Continuous Slider HPF)</option>
                                <option value="0.5">Juno-60 (Discrete 4-Position HPF)</option>
                                <option value="1">Juno-106 (Discrete HPF with Active Bass Boost)</option>
                            </select>
                            <div class="val-lbl">HPF</div>
                        </div>
                        <div class="setting-row">
                            <label>VCF Model</label>
                            <select data-param="modelVCF" onchange="updatePref(this)">
                                <option value="0">Juno-6 (IR3109 ResK & SoftClip)</option>
                                <option value="0.5">Juno-60 (Classic IR3109 Filter)</option>
                                <option value="1">Juno-106 (80017A Integrated Filter)</option>
                            </select>
                            <div class="val-lbl">VCF</div>
                        </div>
                        <div class="setting-row">
                            <label>ADSR Model</label>
                            <select data-param="modelADSR" onchange="updatePref(this)">
                                <option value="0">Juno-6 (Analog RC Curves)</option>
                                <option value="0.5">Juno-60 (Analog RC Envelope)</option>
                                <option value="1">Juno-106 (Digital uPD7811G Linear Ticks)</option>
                            </select>
                            <div class="val-lbl">ADSR</div>
                        </div>
                        <div class="setting-row">
                            <label>Chorus Model</label>
                            <select data-param="modelChorus" onchange="updatePref(this)">
                                <option value="0">Juno-6 (Classic BBD Character)</option>
                                <option value="0.5">Juno-60 (Wide Analog MN3009 BBD)</option>
                                <option value="1">Juno-106 (Standard BBD Chorus & specific hiss)</option>
                            </select>
                            <div class="val-lbl">CHORUS</div>
                        </div>
                        <div class="setting-row">
                            <label>Arpeggiator Model</label>
                            <select data-param="modelArp" onchange="updatePref(this)">
                                <option value="0">Juno-6 (Analog Rate Osc & Schmitt Trigger)</option>
                                <option value="0.5">Juno-60 (Standard Sync Clock Arpeggiator)</option>
                                <option value="1">Juno-106 (No Arpeggiator / Disabled)</option>
                            </select>
                            <div class="val-lbl">ARP</div>
                        </div>
                        <div class="setting-row">
                            <label>Voice Allocator</label>
                            <select data-param="modelPoly" onchange="updatePref(this)">
                                <option value="0">Juno-6 (Rotary voicelimit direct)</option>
                                <option value="0.5">Juno-60 (Classic rotary allocator)</option>
                                <option value="1">Juno-106 (Digital allocator)</option>
                            </select>
                            <div class="val-lbl">POLY</div>
                        </div>
                        <div class="setting-row">
                            <label>Portamento Model</label>
                            <select data-param="modelPorta" onchange="updatePref(this)">
                                <option value="0">Juno-6 (No Portamento)</option>
                                <option value="0.5">Juno-60 (No Portamento)</option>
                                <option value="1">Juno-106 (Portamento Glide)</option>
                            </select>
                            <div class="val-lbl">PORTA</div>
                        </div>
                        <div class="setting-row">
                            <label>Unison Model</label>
                            <select data-param="modelUnison" onchange="updatePref(this)">
                                <option value="0">Juno-6 (No Unison)</option>
                                <option value="0.5">Juno-60 (No Unison)</option>
                                <option value="1">Juno-106 (Unison Mode)</option>
                            </select>
                            <div class="val-lbl">UNISON</div>
                        </div>
                    </div>
                    <div class="service-section" style="margin-top: 25px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 20px;">
                        <div class="service-section-title">Arpeggiator Settings</div>
                        <div class="setting-row">
                            <label>Arpeggiator Enable</label>
                            <select data-param="arpEnabled" onchange="updatePref(this)">
                                <option value="0">OFF</option>
                                <option value="1">ON</option>
                            </select>
                            <div class="val-lbl">ARP</div>
                        </div>
                        <div class="setting-row">
                            <label>Arp Mode</label>
                            <select data-param="arpMode" onchange="updatePref(this)">
                                <option value="0">UP</option>
                                <option value="0.5">DOWN</option>
                                <option value="1">UP & DOWN</option>
                            </select>
                            <div class="val-lbl">MODE</div>
                        </div>
                        <div class="setting-row">
                            <label>Arp Range</label>
                            <select data-param="arpRange" onchange="updatePref(this)">
                                <option value="0">1 OCTAVE</option>
                                <option value="0.5">2 OCTAVES</option>
                                <option value="1">3 OCTAVES</option>
                            </select>
                            <div class="val-lbl">RANGE</div>
                        </div>
                        <div class="setting-row">
                            <label>Arp Rate (Free Run)</label>
                            <input type="range" class="service-slider" data-param="arpRate" min="0" max="1" step="0.01" value="0.5" oninput="updatePref(this)">
                            <div class="val-lbl" id="val-arpRate">0.50</div>
                        </div>
                        <div class="setting-row">
                            <label>Arp Sync to Host</label>
                            <select data-param="arpSync" onchange="updatePref(this)">
                                <option value="0">OFF (Free Run)</option>
                                <option value="1">ON (Tempo Sync)</option>
                            </select>
                            <div class="val-lbl">SYNC</div>
                        </div>
                        <div class="setting-row" id="arp-bpm-row-settings" style="display: none;">
                            <label>Sync BPM</label>
                            <div id="arp-bpm-indicator-settings" style="color: var(--juno-orange, #fa0); font-family: 'Fragment Mono', monospace; font-size: 14px; font-weight: bold; letter-spacing: 1px;">120 BPM</div>
                            <div class="val-lbl">HOST</div>
                        </div>
                        <div class="setting-row">
                            <label>Arp Time Division</label>
                            <select data-param="arpDivision" onchange="updatePref(this)">
                                <option value="0">1/1 (Whole Note)</option>
                                <option value="0.125">1/2 (Half Note)</option>
                                <option value="0.25">1/2T (Half Triplet)</option>
                                <option value="0.375">1/4 (Quarter Note)</option>
                                <option value="0.5">1/4T (Quarter Triplet)</option>
                                <option value="0.625">1/8 (Eighth Note)</option>
                                <option value="0.75">1/8T (Eighth Triplet)</option>
                                <option value="0.875">1/16 (Sixteenth Note)</option>
                                <option value="1">1/16T (Sixteenth Triplet)</option>
                            </select>
                            <div class="val-lbl">DIV</div>
                        </div>
                    </div>
                </div>
                <!-- TAB 4: DIAGNOSTICS -->
                <div id="tab-diagnostics" class="settings-content single-col">
                    <div class="service-section">
                        <div class="service-section-title">Voice Diagnostics</div>
                        <div id="voice-test-grid" class="voice-test-grid"></div>
                    </div>
                    <div class="service-section" style="margin-top: 30px; display: flex; gap: 10px; flex-wrap: wrap;">
                         <div style="display: flex; flex-direction: column; gap: 8px;">
                            <button class="tuning-btn" id="btn-test-scale" onclick="ServiceMode.playTestScale()">PLAY TEST SCALE</button>
                            <button class="tuning-btn" id="btn-record-audio" onclick="ServiceMode.toggleRecord()">
                                <span class="record-dot"></span><span id="record-text">RECORD AUDIO</span>
                            </button>
                         </div>
                          <button class="tuning-btn" onclick="ServiceMode.startSweep()">VCF SWEEP</button>
                         <button class="tuning-btn" onclick="ServiceMode.exportCalibration()">EXPORT CALIBRATION JSON</button>
                         <button class="tuning-btn" onclick="ServiceMode.importCalibration()">IMPORT CALIBRATION JSON</button>
                    </div>
                </div>
            </div>
            <div class="settings-footer" style="gap: 15px; padding: 20px; border-top: 1px solid #222; background: rgba(0,0,0,0.2);">
                <button class="tuning-btn" style="max-width: 180px; background: #600;" onclick="ServiceMode.resetCalibration()">FACTORY RESET</button>
                <button class="tuning-btn" style="max-width: 140px; background: #333; font-size: 14px;" onclick="hideGlobalSettings()">CLOSE</button>
            </div>
        </div>
    `;
