<script lang="ts">
  import FirmwareFlasher from './FirmwareFlasher.svelte';
  import { KairoBleClient, type KairoInfo, type KairoStatus } from './kairoBle';
  type SerialPortLike = { open: (options: { baudRate: number }) => Promise<void>; close: () => Promise<void>; getInfo?: () => { usbVendorId?: number; usbProductId?: number } };
  type WebSerial = { requestPort: () => Promise<SerialPortLike> };
  type Page = 'overview' | 'apps' | 'firmware' | 'device';
  let page = $state<Page>('overview');
  let kairo = $state<KairoBleClient | null>(null);
  let deviceInfo = $state<KairoInfo | null>(null);
  let deviceStatus = $state<KairoStatus | null>(null);
  let installedApps = $state<string[]>([]);
  let appBusy = $state(false);
  let appId = $state('hello');
  let usbPort = $state<SerialPortLike | null>(null);
  let usbConnected = $state(false);
  let usbPortInfo = $state('');
  let connected = $state(false);
  let connecting = $state(false);
  let notice = $state('');
  let error = $state(false);
  let search = $state('');
  let category = $state('All apps');
  let settings = $state(false);
  let compact = $state(false);
  const bluetoothSupported = typeof navigator !== 'undefined' && 'bluetooth' in navigator;
  const serialSupported = typeof navigator !== 'undefined' && 'serial' in navigator;
  const titles: Record<Page,string> = { overview:'Overview', apps:'App store', firmware:'Firmware center', device:'My device' };
  const nav: {id:Page;label:string;icon:string}[] = [{id:'overview',label:'Overview',icon:'⌂'},{id:'apps',label:'App store',icon:'▦'},{id:'firmware',label:'Firmware',icon:'↥'},{id:'device',label:'My device',icon:'◉'}];
  function announce(value:string, isError=false) { notice=value; error=isError; }
  function go(value:Page) { page=value; notice=''; }
  async function connectDevice() {
    if (!bluetoothSupported) { announce('Web Bluetooth is unavailable. Use Chrome or Edge over HTTPS.',true); return; }
    connecting=true; notice='';
    try {
      const client=await KairoBleClient.connect();
      kairo=client; connected=true;
      client.onDisconnect(()=>{connected=false;kairo=null;deviceInfo=null;deviceStatus=null;installedApps=[];announce('Kairo disconnected.');});
      const [info,status,apps]=await Promise.all([client.readInfo(),client.readStatus(),client.listApps()]);
      deviceInfo=info;deviceStatus=status;installedApps=apps.apps;
      announce('Connected to '+client.name+'. Device identity, status and app inventory loaded.');
    } catch (e) { const reason=e instanceof Error?e.message:'Could not connect to Kairo.'; if (!reason.toLowerCase().includes('cancel')) announce(reason,true); }
    finally { connecting=false; }
  }
  function disconnectDevice() { kairo?.disconnect(); kairo=null; connected=false;deviceInfo=null;deviceStatus=null;installedApps=[];announce('Bluetooth device disconnected.'); }
  async function refreshDevice() {
    if(!kairo)return;
    try { const [info,status,apps]=await Promise.all([kairo.readInfo(),kairo.readStatus(),kairo.listApps()]);deviceInfo=info;deviceStatus=status;installedApps=apps.apps;announce('Device information refreshed.'); }
    catch(e){announce(e instanceof Error?e.message:'Could not refresh device information.',true);}
  }
  async function launchApp() {
    if(!kairo)return; appBusy=true;
    try { const result=await kairo.runApp(appId.trim());announce(result.accepted?'App launch request accepted.':'Device rejected the app launch.',!result.accepted); }
    catch(e){announce(e instanceof Error?e.message:'Could not launch app.',true);}
    finally{appBusy=false;}
  }
  async function connectUsbDevice() {
    if (!serialSupported) { announce('Web Serial is unavailable. Use Chrome or Edge on desktop over HTTPS or localhost.',true); return; }
    connecting=true; notice='';
    try {
      const serial=(navigator as Navigator & {serial?:WebSerial}).serial;
      if (!serial) throw new Error('Web Serial API is unavailable in this browser.');
      const selected=await serial.requestPort();
      await selected.open({baudRate:115200});
      const info=selected.getInfo?.();
      usbPort=selected; usbConnected=true;
      usbPortInfo=info?.usbVendorId ? 'USB VID 0x'+info.usbVendorId.toString(16).padStart(4,'0').toUpperCase()+(info.usbProductId?' / PID 0x'+info.usbProductId.toString(16).padStart(4,'0').toUpperCase():'') : 'USB serial port';
      announce('USB serial port opened at 115200 baud. This confirms a serial connection only; ESP32 identity and flashing are not implemented.');
    } catch (e) {
      const reason=e instanceof Error?e.message:'Could not open the USB serial port.';
      if (!reason.toLowerCase().includes('cancel')) announce(reason+' Check that the cable supports data, the board is visible to the OS, and no other app is using the port.',true);
    } finally { connecting=false; }
  }
  function disconnectUsbDevice() {
    const port=usbPort; usbPort=null; usbConnected=false; usbPortInfo='';
    if (port) void port.close().catch(()=>{});
    announce('USB serial port closed.');
  }
</script>
<svelte:head><title>Kairo — Your companion, connected</title><meta name="description" content="The control center for your Kairo-powered Cheeko Gotchi." /></svelte:head>
<div class="shell" class:compact>
  <aside class="sidebar">
    <a class="brand" href="#overview" onclick={(e)=>{e.preventDefault();go('overview')}}><span class="mark"><i></i><i></i><i></i></span><span class="brand-name">kairo<small>COMPANION OS</small></span></a>
    <div class="side-label">WORKSPACE</div>
    <nav aria-label="Main navigation">{#each nav as item}<button class:active={page===item.id} class="nav-link" onclick={()=>go(item.id)}><span class="nav-icon">{item.icon}</span>{item.label}{#if item.id==='apps'}<small>0</small>{/if}</button>{/each}</nav>
    <div class="spacer"></div>
    <div class="device-mini"><span class="avatar">k</span><span class="device-name"><b>{connected?(kairo?.name||'Cgotchi'):'Cheeko Gotchi'}</b><small><i class:online={connected}></i>{connected?'CONNECTED':'NOT CONNECTED'}</small></span><button onclick={()=>go('device')} aria-label="Device details">···</button></div>
    <button class="settings-link" onclick={()=>settings=true}>⚙　Settings</button><div class="side-foot">KAIRO PORTAL <span>0.2.0</span></div>
  </aside>
  <main>
    <header><div class="crumb">WORKSPACE <b>/</b> {titles[page]}</div><div class="top-actions"><span class="connection"><i class:online={connected || usbConnected}></i>{connected?'Bluetooth connected':usbConnected?'USB connected':'No device connected'}</span>{#if connected}<button class="btn outline" onclick={disconnectDevice}>Disconnect BLE</button>{:else}<button class="btn primary" onclick={connectDevice} disabled={connecting}>{connecting?'Connecting…':'＋ Connect BLE'}</button>{/if}{#if usbConnected}<button class="btn outline" onclick={disconnectUsbDevice}>Disconnect USB</button>{:else}<button class="btn outline" onclick={connectUsbDevice} disabled={connecting}>Connect USB</button>{/if}<button class="profile" onclick={()=>settings=true}>K</button></div></header>
    {#if notice}<div class:bad={error} class="notice"><span>{error?'!':'i'}</span>{notice}<button onclick={()=>notice=''}>×</button></div>{/if}
    {#if page==='overview'}
      <section class="welcome"><div><div class="eyebrow">YOUR PERSONAL DEVICE HUB</div><h1>Welcome to <em>Kairo.</em></h1><p>Everything your Cheeko Gotchi needs, in one place.</p></div><span class="date-chip">✳　YOUR COMPANION, AT A GLANCE</span></section>
      <section class="hero">
        <div class="hero-grid"></div><div class="hero-copy"><div class="hero-kicker">✳　MEET YOUR DESK COMPANION</div><h2>A little world<br/>of its <em>own.</em></h2><p>Connect your Cheeko Gotchi. Discover new experiences, keep it updated, and make it yours.</p><button class="btn light" onclick={()=>connected?go('device'):connectDevice()} disabled={connecting}>{connected?'View your device':connecting?'Waiting for device…':'Connect your Cgotchi'}　↗</button></div>
        <div class="mascot-stage"><div class="orbit one"></div><div class="orbit two"></div><div class="mascot"><div class="ear left"></div><div class="ear right"></div><div class="face"><i></i><i></i><b></b></div><div class="body"></div></div><span class="float top">✦ KAIRO</span><span class="float bottom">● ALWAYS CURIOUS</span><span class="spark">✧</span></div><span class="hero-index">01 / COMPANION</span>
      </section>
      <section class="section-head"><div><div class="eyebrow">AT A GLANCE</div><h2>Your device</h2></div><button class="link" onclick={()=>go('device')}>Device details →</button></section>
      <section class="metrics"><article><div class="metric-top"><span class="metric-icon rose">◉</span><small>{connected?'ONLINE':'OFFLINE'}</small></div><label>CONNECTION</label><strong>{connected?'Connected':'Not connected'}</strong><p>{connected?(kairo?.name||'Bluetooth device'):'Connect your companion to begin'}</p></article><article><div class="metric-top"><span class="metric-icon violet">▦</span><small>CATALOG</small></div><label>INSTALLED APPS</label><strong>—</strong><p>Inventory appears when device protocol is ready</p></article><article><div class="metric-top"><span class="metric-icon amber">↥</span><small>SYSTEM</small></div><label>FIRMWARE VERSION</label><strong>—</strong><p>Connect a device to read its version</p></article></section>
      <section class="section-head"><div><div class="eyebrow">MAKE IT YOURS</div><h2>Explore Kairo</h2></div></section>
      <section class="features"><button onclick={()=>go('apps')}><span class="feature-icon rose">▦</span><b>Discover apps</b><small>Find new ways to play, learn and create.</small><i>↗</i></button><button onclick={()=>go('firmware')}><span class="feature-icon amber">↥</span><b>Firmware updates</b><small>Explore compatible system releases.</small><i>↗</i></button><button onclick={()=>go('device')}><span class="feature-icon violet">⌘</span><b>Device settings</b><small>Check connection and device capabilities.</small><i>↗</i></button></section>
    {:else if page==='apps'}
      <section class="page-intro"><div class="eyebrow">THE KAIRO COLLECTION</div><h1>Find your <em>next favorite.</em></h1><p>A growing collection of experiences made for your Cheeko Gotchi.</p></section>
      <section class="toolbar"><div class="search"><span>⌕</span><input bind:value={search} placeholder="Search apps…" aria-label="Search apps"/></div><div class="filters">{#each ['All apps','Games','Productivity','Utilities'] as c}<button class:selected={category===c} onclick={()=>category=c}>{c}</button>{/each}</div></section>
      {#if connected}
        {#if installedApps.filter((id)=>id.toLowerCase().includes(search.toLowerCase())).length}
          <section class="installed-apps">{#each installedApps.filter((id)=>id.toLowerCase().includes(search.toLowerCase())) as id}<article class="installed-app"><span class="app-glyph">✳</span><div><b>{id}</b><small>Installed on your Cheeko Gotchi · Lua app</small></div><button class="btn primary" onclick={()=>{appId=id;void launchApp();}} disabled={appBusy}>Run app ↗</button></article>{/each}</section>
        {:else}
          <section class="empty"><div class="empty-icon">⌕</div><div class="eyebrow">APP INVENTORY</div><h2>No matching <em>apps.</em></h2><p>{installedApps.length?'Try a different search.':'Your device has not reported any installed apps yet.'}</p></section>
        {/if}
      {:else}
        <section class="empty"><div class="empty-icon">✳</div><div class="eyebrow">CONNECT YOUR COMPANION</div><h2>Your apps live on <em>your device.</em></h2><p>Connect your Kairo over Bluetooth to load its installed app inventory and launch local experiences.</p><button class="btn primary" onclick={connectDevice} disabled={connecting}>{connecting?'Connecting…':'Connect Kairo'}</button></section>
      {/if}
    {:else if page==='firmware'}
      <FirmwareFlasher />
    {:else}
      <section class="page-intro"><div class="eyebrow">YOUR COMPANION</div><h1>Meet your <em>device.</em></h1><p>Connection, identity and hardware information for your Cheeko Gotchi.</p></section>
      <section class="device-layout"><article class="device-card"><div class="device-card-head"><span class="eyebrow">DEVICE PROFILE</span><small class:good={connected}>{connected?'● CONNECTED':'● NOT CONNECTED'}</small></div><div class="device-drawing"><div class="device-ring"></div><div class="device-screen"><b>••</b><i>⌣</i></div></div><h2>{connected?(kairo?.name||'Cgotchi'):'Cheeko Gotchi'}</h2><p>Your Kairo companion</p>{#if connected}<button class="btn outline full" onclick={disconnectDevice}>Disconnect device</button>{:else}<button class="btn primary full" onclick={connectDevice} disabled={connecting}>{connecting?'Connecting…':'Connect device'}</button>{/if}</article><article class="details"><div class="eyebrow">DEVICE INFORMATION</div><div class="detail"><span>Device name</span><b>{kairo?.name||'Cheeko Gotchi'}</b></div><div class="detail"><span>Connection</span><b>{connected?'Bluetooth LE':usbConnected?'USB Serial':'—'}</b></div><div class="detail"><span>USB port</span><b>{usbConnected?usbPortInfo:'Not connected'}</b></div><div class="detail"><span>Device identifier</span><b>{kairo?.id?kairo.id.slice(0,12)+'…':'—'}</b></div><div class="detail"><span>Firmware version</span><b>{deviceInfo?.firmware||"Not available"}</b></div><div class="detail"><span>Hardware revision</span><b>{deviceInfo?.hardware||"Not available"}</b></div><div class="detail"><span>Device model</span><b>{deviceInfo?.model||"—"}</b></div><div class="detail"><span>Display</span><b>{deviceStatus?.display||"—"}</b></div><div class="detail"><span>Touch</span><b>{deviceStatus?.touch||"—"}</b></div><div class="detail"><span>Motion</span><b>{deviceStatus?.motion||"—"}</b></div><div class="detail"><span>Audio</span><b>{deviceStatus?.audio||"—"}</b></div><div class="protocol"><b>ⓘ</b><p>Encrypted Kairo GATT protocol connected. Metadata and app inventory are read directly from firmware.</p></div><div class="detail"><span>Installed apps</span><b>{installedApps.length}</b></div><div class="app-list">{#each installedApps as id}<span>{id}</span>{:else}<span>No apps reported by device</span>{/each}</div><div class="launch-app"><label for="app-id">Launch installed app</label><div><input id="app-id" bind:value={appId} placeholder="hello"/><button class="btn primary" onclick={launchApp} disabled={!connected||appBusy}>{appBusy?"Sending…":"Run app"}</button></div></div><button class="btn outline full" onclick={refreshDevice} disabled={!connected}>Refresh device data</button></article></section>
    {/if}
    <footer>© 2026 KAIRO · A SAMOCHI PROJECT <span>MADE FOR YOUR LITTLE WORLD　✳</span></footer>
  </main>
</div>
{#if settings}<div class="backdrop" role="presentation" onclick={(e)=>{if(e.target===e.currentTarget)settings=false}}><section class="modal" role="dialog" aria-modal="true" aria-labelledby="settings-title"><button class="close" onclick={()=>settings=false}>×</button><div class="eyebrow">PREFERENCES</div><h2 id="settings-title">Portal settings</h2><p>Personalize your Kairo experience.</p><div class="setting"><span><b>Compact sidebar</b><small>Use a narrower navigation rail.</small></span><button class:enabled={compact} class="toggle" role="switch" aria-checked={compact} onclick={()=>compact=!compact}><i></i></button></div><div class="setting"><span><b>Portal version</b><small>Kairo Portal · Preview</small></span><small>0.2.0</small></div><div class="setting"><span><b>Device support</b><small>Web Bluetooth and Web Serial</small></span><small>Browser-based</small></div></section></div>{/if}
