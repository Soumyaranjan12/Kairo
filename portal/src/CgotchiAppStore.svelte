<script lang="ts">
  import { onMount } from 'svelte';
  import { CgotchiUsbClient, type CgotchiAppDescriptor } from './cgotchiUsb';

  type CatalogApp = {
    id: string;
    name: string;
    version: string;
    description: string;
    target: string;
    coreAbi: number;
    minDisplay: { width: number; height: number; layouts: string[] };
    bundle: string;
    sizeBytes: number;
    sha256: string;
  };

  let apps = $state<CatalogApp[]>([]);
  let installed = $state<CgotchiAppDescriptor[]>([]);
  let client = $state<CgotchiUsbClient | null>(null);
  let loading = $state(true);
  let connecting = $state(false);
  let busyApp = $state('');
  let progress = $state(0);
  let search = $state('');
  let notice = $state('');
  let failed = $state(false);
  let catalogError = $state('');

  const serialSupported = typeof navigator !== 'undefined' && 'serial' in navigator;

  function announce(message: string, isError = false) {
    notice = message;
    failed = isError;
  }

  async function loadCatalog() {
    loading = true;
    catalogError = '';
    try {
      const response = await fetch(import.meta.env.BASE_URL + 'catalog/apps.json', { cache: 'no-store' });
      if (!response.ok) throw new Error('App catalog could not be loaded (HTTP ' + response.status + ').');
      const data = await response.json() as { schemaVersion?: number; apps?: CatalogApp[] };
      if (data.schemaVersion !== 1 || !Array.isArray(data.apps)) throw new Error('The published app catalog has an unsupported format.');
      apps = data.apps;
    } catch (error) {
      catalogError = error instanceof Error ? error.message : 'Could not load the app catalog.';
    } finally {
      loading = false;
    }
  }

  async function connectUsb() {
    connecting = true;
    notice = '';
    try {
      client = await CgotchiUsbClient.connect();
      installed = await client.listApps();
      announce('Cgotchi connected over USB. Device app inventory loaded.');
    } catch (error) {
      if (client) await client.disconnect().catch(() => undefined);
      client = null;
      const message = error instanceof Error ? error.message : 'Could not connect to the Cgotchi.';
      if (!message.toLowerCase().includes('cancel')) announce(message, true);
    } finally {
      connecting = false;
    }
  }

  async function disconnectUsb() {
    const active = client;
    client = null;
    installed = [];
    if (active) await active.disconnect();
    announce('USB device disconnected.');
  }

  function installedApp(appId: string) {
    return installed.find(item => item.appId === appId);
  }

  async function refreshInventory() {
    if (!client) return;
    try {
      installed = await client.listApps();
      announce('Device app inventory refreshed.');
    } catch (error) {
      announce(error instanceof Error ? error.message : 'Could not read installed apps.', true);
    }
  }

  async function installApp(app: CatalogApp) {
    if (!client) return;
    busyApp = app.id;
    progress = 0;
    notice = '';
    try {
      const response = await fetch(import.meta.env.BASE_URL + app.bundle, { cache: 'no-store' });
      if (!response.ok) throw new Error('App bundle download failed (HTTP ' + response.status + ').');
      const buffer = await response.arrayBuffer();
      if (buffer.byteLength !== app.sizeBytes) throw new Error('Downloaded app bundle size does not match the catalog. Installation was blocked.');
      await client.install(app.id, new Uint8Array(buffer), app.sha256, value => progress = value);
      await client.startApp(app.id);
      installed = await client.listApps();
      announce(app.name + ' ' + app.version + ' installed and started successfully.');
    } catch (error) {
      announce(error instanceof Error ? error.message : 'App installation failed.', true);
    } finally {
      busyApp = '';
    }
  }

  async function launchApp(app: CatalogApp) {
    if (!client) return;
    busyApp = app.id;
    try {
      await client.startApp(app.id);
      announce(app.name + ' launch request completed.');
    } catch (error) {
      announce(error instanceof Error ? error.message : 'Could not start the app.', true);
    } finally {
      busyApp = '';
    }
  }

  onMount(() => { void loadCatalog(); });
</script>

<section class="page-intro">
  <div class="eyebrow">THE KAIRO COLLECTION</div>
  <h1>Find your <em>next favorite.</em></h1>
  <p>Discover apps and install them directly to your Cgotchi over USB. No firmware flashing required.</p>
</section>

<section class="usb-toolbar">
  <div class="usb-state">
    <span class:online={!!client}></span>
    <div><b>{client ? 'Cgotchi connected' : 'Device not connected'}</b><small>{client ? 'Official MicroPixel USB app protocol' : 'Connect your device to install and launch apps'}</small></div>
  </div>
  {#if client}
    <button class="btn outline" onclick={refreshInventory} disabled={!!busyApp}>Refresh apps</button>
    <button class="btn outline" onclick={disconnectUsb}>Disconnect USB</button>
  {:else}
    <button class="btn primary" onclick={connectUsb} disabled={!serialSupported || connecting}>{connecting ? 'Connecting…' : '＋ Connect Cgotchi over USB'}</button>
  {/if}
</section>

{#if !serialSupported}
  <div class="store-message bad">Web Serial is not available in this browser. Use desktop Chrome or Edge over HTTPS.</div>
{/if}
{#if notice}
  <div class:bad={failed} class="store-message">{notice}</div>
{/if}
{#if catalogError}
  <div class="store-message bad">{catalogError}</div>
{:else if loading}
  <div class="store-empty">Loading the Kairo app catalog…</div>
{:else if apps.length === 0}
  <div class="store-empty">No apps have been published yet.</div>
{:else}
  <section class="store-tools">
    <div class="search"><span>⌕</span><input bind:value={search} placeholder="Search apps…" aria-label="Search apps" /></div>
    <small>{apps.length} published {apps.length === 1 ? 'app' : 'apps'}</small>
  </section>
  <section class="store-grid">
    {#each apps.filter(app => (app.name + ' ' + app.description + ' ' + app.id).toLowerCase().includes(search.toLowerCase())) as app (app.id)}
      {@const local = installedApp(app.id)}
      {@const isCurrent = !!local && local.sha256?.toLowerCase() === app.sha256.toLowerCase()}
      <article class="store-card">
        <div class="store-card-top"><span class="app-glyph">✳</span><span class="store-version">v{app.version}</span></div>
        <div class="eyebrow">ESP32-S3 · {app.target.toUpperCase()}</div>
        <h2>{app.name}</h2>
        <p>{app.description}</p>
        <div class="store-meta"><span>{Math.round(app.sizeBytes / 1024)} KB</span><span>{app.minDisplay.width} × {app.minDisplay.height} min</span><span>{app.coreAbi === 131072 ? 'Core ABI 1' : 'ABI ' + app.coreAbi}</span></div>
        {#if local}
          <div class="installed-state"><i></i>{local.active ? 'Currently running' : 'Installed'}{#if local.version} · v{local.version}{/if}</div>
        {:else}
          <div class="installed-state muted">Not installed on this device</div>
        {/if}
        {#if busyApp === app.id}
          <div class="install-progress"><div style={'width:' + progress + '%'}></div></div>
          <small class="progress-label">{progress < 100 ? 'Installing… ' + progress + '%' : 'Starting app…'}</small>
        {/if}
        {#if local && isCurrent}
          <button class="btn primary store-action" onclick={() => launchApp(app)} disabled={!client || !!busyApp}>{busyApp === app.id ? 'Starting…' : 'Launch app ↗'}</button>
        {:else}
          <button class="btn primary store-action" onclick={() => installApp(app)} disabled={!client || !!busyApp}>{busyApp === app.id ? 'Installing…' : local ? 'Update & launch' : 'Install & launch'}</button>
        {/if}
      </article>
    {/each}
  </section>
{/if}

<div class="store-footnote">App bundles are SHA-256 verified in the browser before transfer. The portal installs app packages only; it does not flash or modify device firmware.</div>

<style>
  .usb-toolbar{display:flex;align-items:center;gap:9px;flex-wrap:wrap;padding:15px 17px;margin:18px 0;border:1px solid #30272e;border-radius:10px;background:#141014}.usb-state{display:flex;align-items:center;gap:11px;flex:1;min-width:220px}.usb-state>span{width:9px;height:9px;border-radius:50%;background:#756b72}.usb-state>span.online{background:#69c78b;box-shadow:0 0 12px #69c78b77}.usb-state b{display:block;font-size:11px}.usb-state small{display:block;color:#968a91;font-size:9px;margin-top:4px}.store-message{padding:12px 14px;margin:12px 0;border:1px solid #3d6149;background:#142018;color:#b5e2c0;border-radius:8px;font-size:10px;line-height:1.6}.store-message.bad{border-color:#713543;background:#2a151a;color:#ff9ba7}.store-tools{display:flex;align-items:center;gap:12px;margin:18px 0}.store-tools .search{flex:1}.store-tools>small{font-size:9px;color:#968a91}.store-grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(230px,1fr));gap:13px}.store-card{padding:18px;border:1px solid #30272e;border-radius:10px;background:#141014;min-width:0}.store-card-top{display:flex;align-items:center;justify-content:space-between;margin-bottom:17px}.app-glyph{width:39px;height:39px;display:grid;place-items:center;border-radius:11px;background:#321923;color:#f18a9a;font-size:20px}.store-version{font:9px 'DM Mono';color:#bbaeb5;border:1px solid #40343c;border-radius:5px;padding:5px 7px}.store-card h2{font-size:19px;letter-spacing:-.5px;margin:7px 0}.store-card p{min-height:38px;color:#a99da4;font-size:10px;line-height:1.65;margin:0 0 15px}.store-meta{display:flex;gap:9px;flex-wrap:wrap;padding:10px 0;border-top:1px solid #30272e;border-bottom:1px solid #30272e;color:#988b93;font:8px 'DM Mono'}.installed-state{display:flex;align-items:center;gap:7px;margin:12px 0;color:#b8e1c4;font-size:9px}.installed-state i{width:6px;height:6px;border-radius:50%;background:#69c78b}.installed-state.muted{color:#92858d}.installed-state.muted:before{content:'';width:6px;height:6px;border-radius:50%;background:#756b72}.install-progress{height:5px;border-radius:6px;background:#30272e;overflow:hidden;margin:10px 0 5px}.install-progress div{height:100%;background:linear-gradient(90deg,#c8334b,#ff7b89);transition:width .15s}.progress-label{display:block;color:#eaa0aa;font:8px 'DM Mono';margin:5px 0}.store-action{width:100%;margin-top:9px}.store-empty{padding:42px 20px;text-align:center;border:1px dashed #453841;border-radius:10px;color:#a99da4;font-size:11px}.store-footnote{margin:18px 0 0;color:#92858d;font-size:9px;line-height:1.7}@media(max-width:520px){.usb-toolbar{align-items:flex-start}.usb-toolbar .btn{width:100%}.store-grid{grid-template-columns:1fr}}
</style>
