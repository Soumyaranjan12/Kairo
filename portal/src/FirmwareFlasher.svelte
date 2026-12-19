<script lang="ts">
  import { ESPLoader, Transport } from 'esptool-js';
  import { onMount } from 'svelte';

  type FlashFile = { offset: number; file: File };
  type SerialPortType = ConstructorParameters<typeof Transport>[0];

  let manifestFile: File | null = $state(null);
  let binaries: File[] = $state([]);
  let selectedPort: SerialPortType | null = $state(null);
  let connected = $state(false);
  let busy = $state(false);
  let progress = $state(0);
  let status = $state('The latest Kairo firmware bundle will load automatically.');
  let logs: string[] = $state([]);
  let chip = $state('Not detected');
  let flashSize = $state('Will be detected by the flasher');
  let error = $state('');
  let bundleStatus = $state('Loading the latest Kairo firmware…');
  let bundleReady = $state(false);
  let activeTransport: Transport | null = null;
  let activeLoader: ESPLoader | null = null;
  let detectedFlashBytes = 0;

  function log(message: string) { logs = [...logs.slice(-99), message]; }
  function fail(message: string) { error = message; status = 'Action required'; log('ERROR: ' + message); }

  async function loadLatestBundle() {
    bundleReady = false;
    bundleStatus = 'Downloading the latest firmware bundle…';
    error = '';
    try {
      const base = import.meta.env.BASE_URL;
      const manifestResponse = await fetch(base + 'firmware/flasher_args.json', { cache: 'no-store' });
      if (!manifestResponse.ok) throw new Error('Latest firmware manifest is not published yet (HTTP ' + manifestResponse.status + ').');
      const manifest = await manifestResponse.json() as { flash_files?: Record<string, string> };
      if (!manifest.flash_files || !Object.keys(manifest.flash_files).length) throw new Error('Published firmware manifest contains no flash images.');
      const names = [...new Set(Object.values(manifest.flash_files).map(path => path.split(/[\\/]/).pop()).filter((name): name is string => !!name))];
      const downloaded = await Promise.all(names.map(async name => {
        const response = await fetch(base + 'firmware/' + encodeURIComponent(name), { cache: 'no-store' });
        if (!response.ok) throw new Error('Firmware image ' + name + ' could not be downloaded (HTTP ' + response.status + ').');
        return new File([await response.blob()], name, { type: 'application/octet-stream' });
      }));
      manifestFile = new File([JSON.stringify(manifest)], 'flasher_args.json', { type: 'application/json' });
      binaries = downloaded;
      bundleReady = true;
      bundleStatus = 'Latest firmware loaded · ' + downloaded.length + ' images';
      status = 'Latest Kairo firmware bundle loaded. Identify the board before flashing.';
      log('Downloaded the published Kairo firmware bundle (' + downloaded.length + ' images).');
    } catch (e) {
      bundleReady = false;
      bundleStatus = e instanceof Error ? e.message : 'Could not load the published firmware bundle.';
      log('Firmware bundle unavailable: ' + bundleStatus);
    }
  }

  onMount(() => { void loadLatestBundle(); });

  async function connect() {
    error = '';
    try {
      const serial = (navigator as Navigator & { serial?: { requestPort: () => Promise<SerialPortType> } }).serial;
      if (!serial) throw new Error('Web Serial is unavailable. Open this portal in current Chrome or Edge on Windows over HTTPS.');
      selectedPort = await serial.requestPort();
      connected = false;
      chip = 'Not identified';
      flashSize = 'Not read yet';
      detectedFlashBytes = 0;
      status = 'USB port selected. Next, identify the ESP32-S3 bootloader.';
      log('USB port selected. No chip identity has been assumed.');
    } catch (e) {
      const message = e instanceof Error ? e.message : 'Could not select USB port.';
      if (!message.toLowerCase().includes('cancel')) fail(message);
    }
  }

  async function identify() {
    if (!selectedPort) { fail('Select the ESP32 USB port first.'); return; }
    busy = true;
    error = '';
    try {
      if (activeTransport) {
        try { await activeTransport.disconnect(); } catch { /* stale session */ }
      }
      const terminal = { clean: () => {}, writeLine: (text: string) => log(text), write: (text: string) => log(text) };
      activeTransport = new Transport(selectedPort, true);
      activeLoader = new ESPLoader({ transport: activeTransport, baudrate: 115200, terminal, debugLogging: false });
      status = 'Synchronizing with the ESP32 ROM bootloader…';
      const description = await activeLoader.main();
      chip = String(description || 'ESP32 connected');
      log('Bootloader response: ' + chip);
      if (!/ESP32-S3/i.test(chip)) {
        throw new Error('Wrong target. Kairo firmware requires ESP32-S3; detected: ' + chip);
      }
      status = 'Reading SPI flash JEDEC ID and capacity…';
      await activeLoader.flashId();
      const detectedSize = await activeLoader.detectFlashSize();
      if (!detectedSize) throw new Error('Could not identify SPI flash capacity from its JEDEC ID. Flashing is blocked.');
      const sizeMatch = /^(\d+)\s*MB$/i.exec(detectedSize);
      if (!sizeMatch) throw new Error('Unrecognized detected flash capacity: ' + detectedSize + '. Flashing is blocked.');
      const sizeMiB = Number(sizeMatch[1]);
      detectedFlashBytes = sizeMiB * 1024 * 1024;
      if (detectedFlashBytes < 8 * 1024 * 1024) throw new Error('Detected flash is only ' + detectedSize + '; Kairo requires at least 8 MiB for its current partition map.');
      connected = true;
      flashSize = detectedSize;
      status = 'ESP32-S3 and SPI flash identified. Flash capacity verified before any write.';
      log('ESP32-S3 identity confirmed. SPI flash capacity: ' + detectedSize + '. No flash contents have been changed.');
    } catch (e) {
      connected = false;
      const message = e instanceof Error ? e.message : 'Could not identify the ESP32-S3.';
      if (activeTransport) { try { await activeTransport.disconnect(); } catch { /* ignore */ } }
      activeTransport = null;
      activeLoader = null;
      detectedFlashBytes = 0;
      fail(message);
    } finally {
      busy = false;
    }
  }

  async function releasePort() {
    if (activeTransport) { try { await activeTransport.disconnect(); } catch { /* already closed */ } }
    activeTransport = null;
    activeLoader = null;
    detectedFlashBytes = 0;
    selectedPort = null;
    connected = false;
    status = 'USB port released.';
    log('USB port released.');
  }

  async function fileToBytes(file: File): Promise<Uint8Array> {
    return new Uint8Array(await file.arrayBuffer());
  }

  async function flash() {
    if (!selectedPort || !manifestFile || !binaries.length) { fail('Select the USB port, flasher_args.json, and every binary listed in that manifest.'); return; }
    busy = true; progress = 0; error = ''; logs = [];
    try {
      const manifest = JSON.parse(await manifestFile.text()) as { flash_files?: Record<string, string>; flash_settings?: { flash_mode?: string; flash_freq?: string; flash_size?: string } };
      if (!manifest.flash_files || typeof manifest.flash_files !== 'object') throw new Error('Invalid ESP-IDF flasher_args.json: flash_files map is missing.');
      const files: FlashFile[] = Object.entries(manifest.flash_files).map(([offset, path]) => {
        const name = path.split(/[\\/]/).pop()?.toLowerCase();
        const file = binaries.find(item => item.name.toLowerCase() === name);
        if (!file) throw new Error('Missing firmware binary: ' + path + '. Select all binaries from the same CI artifact.');
        const address = Number.parseInt(offset, 16);
        if (!Number.isFinite(address) || address < 0) throw new Error('Invalid flash offset: ' + offset);
        return { offset: address, file };
      }).sort((a, b) => a.offset - b.offset);
      if (!files.length) throw new Error('No flashable binaries found in manifest.');
      const total = files.reduce((sum, item) => sum + item.file.size, 0);
      log('Preparing ' + files.length + ' images (' + total.toLocaleString() + ' bytes).');
      if (!activeLoader || !activeTransport || !connected) {
        await identify();
      }
      if (!activeLoader || !activeTransport || !connected) throw new Error('ESP32-S3 bootloader identification did not complete.');
      const loader = activeLoader;
      const expectedFlash = /^(\d+)\s*MB$/i.exec(manifest.flash_settings?.flash_size || '');
      if (!expectedFlash) throw new Error('Firmware manifest does not declare a valid flash size. Flashing is blocked.');
      const expectedBytes = Number(expectedFlash[1]) * 1024 * 1024;
      if (expectedBytes > detectedFlashBytes) throw new Error('This firmware requires ' + expectedFlash[0] + ' flash, but the board has ' + flashSize + '. No firmware was written.');
      for (const item of files) {
        const end = item.offset + item.file.size;
        if (end > detectedFlashBytes) throw new Error(item.file.name + ' exceeds detected flash capacity (' + flashSize + '). No firmware was written.');
      }
      status = 'Writing firmware images…';
      await loader.writeFlash({
        fileArray: await Promise.all(files.map(async item => ({ data: await fileToBytes(item.file), address: item.offset }))),
        flashSize: 'detect',
        flashMode: (manifest.flash_settings?.flash_mode || 'dio') as 'qio' | 'qout' | 'dio' | 'dout',
        flashFreq: (manifest.flash_settings?.flash_freq || '40m') as '80m' | '40m' | '26m' | '20m',
        eraseAll: false,
        compress: true,
        reportProgress: (fileIndex: number, written: number, totalBytes: number) => {
          const completed = files.slice(0, fileIndex).reduce((sum, item) => sum + item.file.size, 0);
          progress = Math.min(99, Math.round(((completed + written) / Math.max(total, 1)) * 100));
        },
      });
      await loader.after('hard_reset');
      if (activeTransport) { try { await activeTransport.disconnect(); } catch { /* reset may close it */ } }
      activeTransport = null; activeLoader = null; selectedPort = null; connected = false;
      progress = 100;
      status = 'Flash operation completed and board reset. Confirm normal boot on the device.';
      log('Flash operation completed. Physical boot validation is still required.');
    } catch (e) {
      fail(e instanceof Error ? e.message : 'Flashing failed. Check the USB cable, boot mode, and firmware bundle.');
    } finally {
      if (error && activeTransport) { try { await activeTransport.disconnect(); } catch { /* already disconnected */ } activeTransport = null; activeLoader = null; connected = false; }
      busy = false;
    }
  }
</script>

<section class="page-intro"><div class="eyebrow">USB FIRMWARE INSTALLER</div><h1>Install Kairo <em>from your browser.</em></h1><p>Flash ESP32-S3 firmware on Windows using Chrome or Edge. No ESP-IDF installation required.</p></section>
<section class="flasher-grid">
  <article class="flasher-panel">
    <div class="flasher-step"><span>01</span><div><b>Connect your board</b><small>Use a data-capable USB-C cable. Close serial monitors first.</small></div><button class="btn outline" onclick={connect} disabled={busy || !!selectedPort}>{selectedPort ? 'Port selected' : 'Select USB port'}</button></div>
    <div class="flasher-step"><span>02</span><div><b>Identify the chip</b><small>Portal synchronizes with the ROM bootloader and verifies ESP32-S3 before enabling writes.</small></div><button class="btn outline" onclick={identify} disabled={busy || !selectedPort || connected}>{busy ? 'Identifying…' : connected ? 'ESP32-S3 identified' : 'Identify ESP32-S3'}</button>{#if selectedPort}<button class="btn outline" onclick={releasePort} disabled={busy}>Release</button>{/if}</div>
    <div class="flasher-step"><span>03</span><div><b>Firmware bundle</b><small>The latest board-matched firmware is downloaded automatically. No manual artifact hunting.</small></div></div>
    <div class="firmware-bundle"><div><b>{bundleStatus}</b><small>{bundleReady ? '16 MiB flash configuration · conservative 8 MiB partition map' : 'The manual bundle picker remains available below.'}</small></div><button class="btn outline" onclick={loadLatestBundle} disabled={busy}>Reload</button><a href={import.meta.env.BASE_URL + 'firmware/kairo-esp32s3-firmware.zip'}>Download ZIP</a></div>
    <details class="manual-bundle"><summary>Manual firmware bundle override</summary>
      <label class="file-picker">ESP-IDF flash manifest <input type="file" accept=".json,application/json" onchange={(e)=>manifestFile=(e.currentTarget.files?.[0] ?? null)} /><small>{manifestFile?.name || 'Choose flasher_args.json'}</small></label>
      <label class="file-picker">Firmware binaries <input type="file" accept=".bin,application/octet-stream" multiple onchange={(e)=>binaries=Array.from(e.currentTarget.files ?? [])} /><small>{binaries.length ? binaries.length + ' binary files selected' : 'Select every .bin file from the extracted artifact'}</small></label>
    </details>
    <div class="flasher-warning"><b>Before you flash</b><p>Confirm the board is a Cheeko Gotchi v1.2 ESP32-S3 and that the bundle matches its flash layout. If automatic bootloader entry fails, hold BOOT, tap RESET, then release BOOT.</p></div>
    <button class="btn primary flash-button" onclick={flash} disabled={busy || !connected || !manifestFile || !binaries.length}>{busy ? 'Flashing…' : '↥  Flash Kairo firmware'}</button>
  </article>
  <article class="flasher-panel status-panel">
    <div class="eyebrow">FLASH SESSION</div><div class="status-title">{busy ? 'Writing firmware' : progress === 100 ? 'Flash completed' : 'Ready when you are'}</div>
    <div class="progress-track"><div style={'width:'+progress+'%'}></div></div><div class="progress-meta"><b>{progress}%</b><span>{status}</span></div>
    <div class="device-fact"><span>Detected chip</span><b>{chip}</b></div><div class="device-fact"><span>SPI flash capacity</span><b>{flashSize}</b></div>
    <div class="log-head">SERIAL / FLASH LOG <span>{logs.length} entries</span></div><pre>{logs.length ? logs.join('\n') : 'Waiting for a flash session…'}</pre>
    {#if error}<div class="flash-error">{error}</div>{/if}
  </article>
</section>
<p class="flasher-footnote">Chip identity and flash capacity are checked before writing. The current board build targets 16 MiB SPI flash while retaining a conservative 8 MiB partition map; the remaining flash is not partitioned. Physical peripheral behavior still requires board validation. This is a development image, not a production-secured release.</p>

<style>
  .flasher-grid{display:grid;grid-template-columns:minmax(0,1.05fr) minmax(300px,.95fr);gap:14px}.flasher-panel{padding:22px;border:1px solid #30272e;border-radius:11px;background:#131013;min-width:0}.flasher-step{display:flex;align-items:center;gap:13px;padding:13px 0;border-bottom:1px solid #30272e}.flasher-step>span{font:10px 'DM Mono';color:#ef7585;border:1px solid #63313e;border-radius:7px;padding:8px}.flasher-step>div{flex:1}.flasher-step b,.file-picker{font-size:11px}.flasher-step small,.file-picker small{display:block;color:#968a91;font-size:9px;line-height:1.6;margin-top:4px}.flasher-step .btn{white-space:nowrap}.firmware-bundle{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-top:16px;padding:12px;border:1px solid #385a43;background:#142018;border-radius:8px}.firmware-bundle>div{flex:1;min-width:160px}.firmware-bundle b{font-size:10px;color:#b5e2c0}.firmware-bundle small{display:block;color:#91a798;font-size:9px;margin-top:4px}.firmware-bundle a{font-size:9px;color:#f3a1ad;text-decoration:underline}.manual-bundle{margin-top:13px;color:#a99da4;font-size:10px}.manual-bundle summary{cursor:pointer}.file-picker{display:block;margin-top:17px;color:#cfc3c9}.file-picker input{display:block;width:100%;margin-top:9px;color:#a99da4;font-size:10px}.file-picker input::file-selector-button{background:#281820;color:#f4d9df;border:1px solid #633441;border-radius:6px;padding:8px 10px;margin-right:10px;cursor:pointer}.flasher-warning{margin-top:20px;padding:13px;border:1px solid #65432d;background:#241b15;border-radius:8px}.flasher-warning b{font-size:10px;color:#f0bd83}.flasher-warning p{font-size:9px;line-height:1.7;color:#c1aaa0;margin:6px 0 0}.flash-button{width:100%;margin-top:17px;padding:13px}.status-panel{display:flex;flex-direction:column}.status-title{font-size:20px;font-weight:800;letter-spacing:-.7px;margin:10px 0 17px}.progress-track{height:7px;background:#30272e;border-radius:9px;overflow:hidden}.progress-track div{height:100%;background:linear-gradient(90deg,#c8334b,#ff7b89);transition:width .2s}.progress-meta{display:flex;gap:12px;align-items:flex-start;margin-top:9px}.progress-meta b{font:11px 'DM Mono';color:#ff8c99}.progress-meta span{font-size:9px;line-height:1.6;color:#a99da4}.device-fact{display:flex;justify-content:space-between;gap:10px;padding:13px 0;border-bottom:1px solid #30272e;font-size:9px}.device-fact span{color:#91858d}.device-fact b{text-align:right;overflow-wrap:anywhere}.log-head{display:flex;justify-content:space-between;margin-top:18px;color:#d8a5ad;font:8px 'DM Mono';letter-spacing:1px}.log-head span{color:#8b7e86}.status-panel pre{white-space:pre-wrap;overflow-wrap:anywhere;max-height:180px;overflow:auto;background:#0b090b;border:1px solid #292229;border-radius:7px;padding:11px;color:#9bc6a9;font:8px/1.7 'DM Mono';margin:9px 0 0}.flash-error{margin-top:12px;padding:10px;background:#2a151a;border:1px solid #713543;border-radius:7px;color:#ff9ba7;font-size:9px}.flasher-footnote{font-size:9px;line-height:1.7;color:#988b93;margin-top:14px}@media(max-width:850px){.flasher-grid{grid-template-columns:1fr}}@media(max-width:540px){.flasher-panel{padding:15px}.flasher-step{flex-wrap:wrap}.flasher-step .btn{margin-left:39px}}
</style>
