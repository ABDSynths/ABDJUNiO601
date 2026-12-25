// parts/modals-settings2.js — Modal Configuración: pestañas Calibración, Routing, Diagnostics, footer.
// Cargado antes de modals.js (facade). < 200 L.
const MODAL_SETTINGS2 = `
                <!-- TAB 2: CALIBRATION PARAMS -->
                <div id="tab-calibration" class="settings-content single-col">
                    <div style="background: rgba(255,255,255,0.02); border-bottom: 1px solid rgba(255,255,255,0.1); padding: 10px; display: flex; justify-content: space-between; align-items: center; margin-bottom: 15px;">
                        <span style="font-size: 11px; font-weight: bold; color: #aaa; text-transform: uppercase; letter-spacing: 1px;">Calibration Parameters</span>
                        <label style="font-size: 10px; display: flex; align-items: center; gap: 8px; color: var(--juno-orange); cursor: pointer; user-select: none;">
                            <input type="checkbox" id="chk-show-all-params" onchange="ServiceMode.toggleShowAllParams(this.checked)" style="cursor: pointer; accent-color: var(--juno-orange);">
                            <span id="calibration-show-all-label">SHOW ALL (SUPER SIX MODE)</span>
                        </label>
                    </div>
                    <div id="calibration-recovery-banner" class="service-section" style="display: none; margin-bottom: 15px; border: 1px solid #a50; background: rgba(170,85,0,0.15); padding: 12px; gap: 12px; align-items: center; justify-content: space-between;">
                        <span style="font-size: 11px; color: #f0c060; line-height: 1.4;">The calibration profile on disk was unreadable and saving is paused. The recovered values (or factory defaults) are loaded in memory.</span>
                        <button class="tuning-btn primary" onclick="acceptRecoveredProfileFromUI()" style="background: #a50; color: white; max-width: 220px;">ACCEPT RECOVERED PROFILE</button>
                    </div>
                    <div id="service-params-list" style="padding-right: 15px;"></div>
                    <div class="service-section" style="margin-top: 15px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 15px;">
                         <button class="tuning-btn primary" id="btn-auto-tune-cal" onclick="ServiceMode.startAutoTune()" style="background: #a50; color: white;">RUN AUTO-VCF TUNE</button>
                    </div>
                    <div class="service-section" style="margin-top: 25px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 20px;">
                        <div class="service-cat-header"><span>DAC Hz Table (J106DACHzTable)</span></div>
                        <div class="service-param-grid" style="grid-template-columns: 1fr;">
                            <div class="service-param-row" style="padding: 10px;">
                                <div style="display: flex; gap: 10px; width: 100%;">
                                    <button class="tuning-btn" style="flex: 1;" id="btn-import-dac" onclick="handleDacTableClick('import')">IMPORT DAC TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1;" id="btn-export-dac" onclick="handleDacTableClick('export')">EXPORT DAC TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1; background: #600;" id="btn-clear-dac" onclick="clearCustomTable('dacHz')">CLEAR DAC TABLE</button>
                                </div>
                                <div id="dac-table-info" style="font-size: 11px; color: #888; text-align: center; margin-top: 8px; font-weight: bold; letter-spacing: 0.5px;">Default Factory Table (4096 values)</div>
                            </div>
                        </div>
                    </div>
                    <div class="service-section" style="margin-top: 25px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 20px;">
                        <div class="service-cat-header"><span>VCA Gain Table (J106VCAGainTable)</span></div>
                        <div class="service-param-grid" style="grid-template-columns: 1fr;">
                            <div class="service-param-row" style="padding: 10px;">
                                <div style="display: flex; gap: 10px; width: 100%;">
                                    <button class="tuning-btn" style="flex: 1;" id="btn-import-vca" onclick="handleVcaTableClick('import')">IMPORT VCA TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1;" id="btn-export-vca" onclick="handleVcaTableClick('export')">EXPORT VCA TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1; background: #600;" id="btn-clear-vca" onclick="clearCustomTable('vcaGain')">CLEAR VCA TABLE</button>
                                </div>
                                <div id="vca-table-info" style="font-size: 11px; color: #888; text-align: center; margin-top: 8px; font-weight: bold; letter-spacing: 0.5px;">Default Factory Table (256 values)</div>
                            </div>
                        </div>
                    </div>
                    <div class="service-section" style="margin-top: 25px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 20px;">
                        <div class="service-cat-header"><span>LFO Speed Table</span></div>
                        <div class="service-param-grid" style="grid-template-columns: 1fr;">
                            <div class="service-param-row" style="padding: 10px;">
                                <div style="display: flex; gap: 10px; width: 100%;">
                                    <button class="tuning-btn" style="flex: 1;" id="btn-import-lfo-speed" onclick="handleLfoSpeedTableClick('import')">IMPORT LFO SPEED TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1;" id="btn-export-lfo-speed" onclick="handleLfoSpeedTableClick('export')">EXPORT LFO SPEED TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1; background: #600;" id="btn-clear-lfo-speed" onclick="clearCustomTable('lfoSpeed')">CLEAR LFO SPEED TABLE</button>
                                </div>
                                <div id="lfo-speed-table-info" style="font-size: 11px; color: #888; text-align: center; margin-top: 8px; font-weight: bold; letter-spacing: 0.5px;">Default Factory Table (128 values)</div>
                            </div>
                        </div>
                    </div>
                    <div class="service-section" style="margin-top: 25px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 20px;">
                        <div class="service-cat-header"><span>LFO Ramp Table</span></div>
                        <div class="service-param-grid" style="grid-template-columns: 1fr;">
                            <div class="service-param-row" style="padding: 10px;">
                                <div style="display: flex; gap: 10px; width: 100%;">
                                    <button class="tuning-btn" style="flex: 1;" id="btn-import-lfo-ramp" onclick="handleLfoRampTableClick('import')">IMPORT LFO RAMP TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1;" id="btn-export-lfo-ramp" onclick="handleLfoRampTableClick('export')">EXPORT LFO RAMP TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1; background: #600;" id="btn-clear-lfo-ramp" onclick="clearCustomTable('lfoRamp')">CLEAR LFO RAMP TABLE</button>
                                </div>
                                <div id="lfo-ramp-table-info" style="font-size: 11px; color: #888; text-align: center; margin-top: 8px; font-weight: bold; letter-spacing: 0.5px;">Default Factory Table (8 values)</div>
                            </div>
                        </div>
                    </div>
                    <div class="service-section" style="margin-top: 25px; border-top: 1px solid rgba(255,255,255,0.1); padding-top: 20px;">
                        <div class="service-cat-header"><span>Sub-Osc Level Curve</span></div>
                        <div class="service-param-grid" style="grid-template-columns: 1fr;">
                            <div class="service-param-row" style="padding: 10px;">
                                <div style="display: flex; gap: 10px; width: 100%;">
                                    <button class="tuning-btn" style="flex: 1;" id="btn-import-sub-level" onclick="handleSubLevelTableClick('import')">IMPORT SUB-OSC LEVEL TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1;" id="btn-export-sub-level" onclick="handleSubLevelTableClick('export')">EXPORT SUB-OSC LEVEL TABLE (.CSV)</button>
                                    <button class="tuning-btn" style="flex: 1; background: #600;" id="btn-clear-sub-level" onclick="clearCustomTable('subLevel')">CLEAR SUB-OSC LEVEL TABLE</button>
                                </div>
                                <div id="sub-level-table-info" style="font-size: 11px; color: #888; text-align: center; margin-top: 8px; font-weight: bold; letter-spacing: 0.5px;">Default Factory Table (11 values)</div>
                            </div>
                        </div>
                    </div>
                </div>
`;
