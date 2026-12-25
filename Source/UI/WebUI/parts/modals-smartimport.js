// parts/modals-smartimport.js — Template HTML del modal Smart Import.
// Cargado antes de modals.js (facade). < 200 L.
const MODAL_SMART_IMPORT = `
        <div class="smart-import-container">
            <div class="smart-import-header">
                <div style="display: flex; align-items: center; gap: 12px;">
                    <span style="font-size: 14px; font-weight: bold; color: #fa0; letter-spacing: 1px;">SMART IMPORT</span>
                    <span id="si-format-badge" style="font-size: 10px; font-weight: bold; color: #000; background: #fa0; padding: 2px 8px; border-radius: 3px; letter-spacing: 1px; text-transform: uppercase;">TAPE</span>
                    <span id="si-fileName" style="font-size: 11px; color: #888; font-family: monospace;"></span>
                </div>
                <button class="close-btn" onclick="closeSmartImport()" style="color: #666; font-size: 22px;">&times;</button>
            </div>
            <div class="smart-import-body">
                <div id="si-progress-section" style="border-bottom: 1px solid #1a1a1a;">
                    <div class="si-section-header" style="padding: 8px 20px; font-size: 9px; color: #666; text-transform: uppercase; letter-spacing: 1px; background: rgba(0,0,0,0.2);">
                        <span>PROGRESS LOG</span>
                        <span id="si-progress-status" style="float: right; color: #fa0; font-weight: bold;">ANALYZING...</span>
                    </div>
                    <div id="si-progress-log" class="styled-scroll" style="padding: 8px 20px; max-height: 120px; overflow-y: auto; font-family: 'Courier New', monospace; font-size: 10px; line-height: 1.6; background: rgba(0,0,0,0.15);">
                        <div style="color: #555;">Waiting for analysis...</div>
                    </div>
                </div>
                <div id="si-results-section" style="display: none; flex: 1; overflow-y: auto; padding: 15px 20px;">
                    <div id="si-preset-summary" style="margin-bottom: 15px; display: none;">
                        <div class="si-section-header" style="font-size: 9px; color: #666; text-transform: uppercase; letter-spacing: 1px; margin-bottom: 8px;">IMPORT SUMMARY</div>
                        <div id="si-summary-grid" style="display: grid; grid-template-columns: 1fr 1fr 1fr 1fr; gap: 8px;">
                            <div class="si-metric-card"><div class="si-metric-label">PRESETS</div><div class="si-metric-value" id="si-preset-count">-</div></div>
                            <div class="si-metric-card"><div class="si-metric-label">BANKS</div><div class="si-metric-value" id="si-bank-count">-</div></div>
                            <div class="si-metric-card"><div class="si-metric-label">TYPE</div><div class="si-metric-value" id="si-import-type" style="font-size: 10px;">-</div></div>
                            <div class="si-metric-card"><div class="si-metric-label">FORMAT</div><div class="si-metric-value" id="si-import-format" style="font-size: 10px;">-</div></div>
                        </div>
                    </div>
                    <div id="si-preset-names-section" style="margin-bottom: 15px; display: none;">
                        <div class="si-section-header" style="font-size: 9px; color: #666; text-transform: uppercase; letter-spacing: 1px; margin-bottom: 8px;">PRESET NAMES</div>
                        <div id="si-preset-names" class="styled-scroll" style="max-height: 120px; overflow-y: auto; background: rgba(0,0,0,0.15); border: 1px solid #1a1a1a; border-radius: 3px; padding: 6px 10px; font-family: 'Courier New', monospace; font-size: 10px; line-height: 1.8;"></div>
                    </div>
                    <div id="si-tape-section" style="display: none;">
                        <div style="margin-bottom: 15px;">
                            <div class="si-section-header" style="font-size: 9px; color: #666; text-transform: uppercase; letter-spacing: 1px; margin-bottom: 8px;">SIGNAL QUALITY</div>
                            <div id="si-metrics-grid" style="display: grid; grid-template-columns: 1fr 1fr 1fr 1fr; gap: 8px;">
                                <div class="si-metric-card"><div class="si-metric-label">SNR</div><div class="si-metric-value" id="si-snr">- dB</div><div class="si-metric-badge" id="si-snr-badge"></div></div>
                                <div class="si-metric-card"><div class="si-metric-label">JITTER</div><div class="si-metric-value" id="si-jitter">- %</div><div class="si-metric-badge" id="si-jitter-badge"></div></div>
                                <div class="si-metric-card"><div class="si-metric-label">DROPOUTS</div><div class="si-metric-value" id="si-dropouts">- %</div><div class="si-metric-badge" id="si-dropouts-badge"></div></div>
                                <div class="si-metric-card"><div class="si-metric-label">DURATION</div><div class="si-metric-value" id="si-duration">- s</div><div class="si-metric-badge" id="si-quality-badge" style="background: #555;">-</div></div>
                            </div>
                        </div>
                        <div style="margin-bottom: 15px;">
                            <div class="si-section-header" style="font-size: 9px; color: #666; text-transform: uppercase; letter-spacing: 1px; margin-bottom: 8px;">DECODER RESULTS</div>
                            <div id="si-decoder-list"></div>
                        </div>
                        <div>
                            <div class="si-section-header" style="font-size: 9px; color: #666; text-transform: uppercase; letter-spacing: 1px; margin-bottom: 5px;">WAVEFORM</div>
                            <div style="position: relative; background: #000; border: 1px solid #222; border-radius: 4px; overflow: hidden;">
                                <canvas id="si-waveform-canvas" width="740" height="80" style="width: 100%; height: 80px; display: block;"></canvas>
                            </div>
                        </div>
                    </div>
                    <div id="si-sysex-section" style="display: none; margin-bottom: 15px;">
                        <div class="si-section-header" style="font-size: 9px; color: #666; text-transform: uppercase; letter-spacing: 1px; margin-bottom: 8px;">SYSEX DETAILS</div>
                        <div id="si-sysex-grid" style="display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 8px;">
                            <div class="si-metric-card"><div class="si-metric-label">DEVICE ID</div><div class="si-metric-value" id="si-sysex-device" style="font-size: 12px;">-</div></div>
                            <div class="si-metric-card"><div class="si-metric-label">FUNCTION</div><div class="si-metric-value" id="si-sysex-function" style="font-size: 10px;">-</div></div>
                            <div class="si-metric-card"><div class="si-metric-label">CHECKSUM</div><div class="si-metric-value" id="si-sysex-checksum" style="font-size: 11px;">-</div></div>
                        </div>
                        <div id="si-sysex-hex" style="margin-top: 8px; background: rgba(0,0,0,0.15); border: 1px solid #1a1a1a; border-radius: 3px; padding: 8px; font-family: 'Courier New', monospace; font-size: 9px; color: #888; word-break: break-all; max-height: 60px; overflow-y: auto;"></div>
                    </div>
                    <div id="si-csv-section" style="display: none; margin-bottom: 15px;">
                        <div class="si-section-header" style="font-size: 9px; color: #666; text-transform: uppercase; letter-spacing: 1px; margin-bottom: 8px;">CSV PARAMETERS</div>
                        <div id="si-csv-grid" style="display: grid; grid-template-columns: 1fr 1fr; gap: 8px;">
                            <div class="si-metric-card"><div class="si-metric-label">COLUMNS</div><div class="si-metric-value" id="si-csv-columns" style="font-size: 12px;">-</div></div>
                            <div class="si-metric-card"><div class="si-metric-label">PARAMETERS</div><div class="si-metric-value" id="si-csv-params" style="font-size: 10px;">-</div></div>
                        </div>
                        <div id="si-csv-column-list" style="margin-top: 8px; background: rgba(0,0,0,0.15); border: 1px solid #1a1a1a; border-radius: 3px; padding: 8px; font-family: 'Courier New', monospace; font-size: 9px; color: #aaa; max-height: 60px; overflow-y: auto;"></div>
                    </div>
                </div>
            </div>
            <div class="smart-import-footer">
                <button class="footer-btn" onclick="closeSmartImport()" style="padding: 8px 20px;">CANCEL</button>
                <button class="footer-btn primary" onclick="confirmSmartImport()" id="btn-si-import" disabled style="padding: 8px 20px; background: #0a4; border-color: #0a4;">IMPORT SELECTED</button>
            </div>
        </div>
    `;
