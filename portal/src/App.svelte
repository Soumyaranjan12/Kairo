<script lang="ts">
  type DeviceLike = {
    name?: string;
    id: string;
    gatt?: {
      connected: boolean;
      connect: () => Promise<{ disconnect: () => void }>;
      disconnect: () => void;
    };
    addEventListener: (type: string, listener: () => void) => void;
  };

  type BluetoothLike = {
    requestDevice: (options: { acceptAllDevices: boolean; optionalServices: string[] }) => Promise<DeviceLike>;
  };

  let device: DeviceLike | null = $state(null);
  let connecting = $state(false);
  let error = $state('');
  let activeTab = $state('overview');
  let serialSupported = $state('serial' in navigator);
  let bluetoothSupported = $state('bluetooth' in navigator);
  let connected = $state(false);

  const bluetooth = (navigator as Navigator & { bluetooth?: BluetoothLike }).bluetooth;

  async function connectDevice() {
    error = '';
    if (!bluetooth) {
      error = 'Web Bluetooth is not available in this browser. Use a supported desktop Chromium browser over HTTPS, or localhost.';
      return;
    }
    connecting = true;
    try {
      const selected = await bluetooth.requestDevice({
        acceptAllDevices: true,
        optionalServices: [],
      });
      if (!selected.gatt) throw new Error('The selected device does not expose GATT.');
      await selected.gatt.connect();
      device = selected;
      connected = true;
      selected.addEventListener('gattserverdisconnected', () => {
        connected = false;
      });
    } catch (cause) {
      const message = cause instanceof Error ? cause.message : 'Could not connect to the device.';
      if (!message.toLowerCase().includes('cancel')) error = message;
    } finally {
      connecting = false;
    }
  }

  function disconnectDevice() {
    device?.gatt?.disconnect();
    connected = false;
    device = null;
  }

  function openFlasher() {
    error = serialSupported
      ? 'Desktop serial flashing is planned. The ESP32 target, bootloader flow and signed firmware package format must be wired before flashing is enabled.'
      : 'Web Serial is not supported here. Use a compatible desktop Chromium browser over HTTPS for USB firmware flashing.';
  }
</script>

<svelte:head>
  <title>Samochi Portal</title>
</svelte:head>

<div class="shell">
  <aside class="sidebar">
    <a class="brand" href="/" aria-label="Samochi home">
      <span class="brand-mark">S</span>
      <span><strong>samochi</strong><small>DEVICE PORTAL</small></span>
    </a>
    <div class="nav-label">WORKSPACE</div>
    <button class:active={activeTab === 'overview'} onclick={() => activeTab = 'overview'}>◈ <span>Overview</span></button>
    <button class:active={activeTab === 'apps'} onclick={() => activeTab = 'apps'}>▦ <span>App library</span><em>0</em></button>
    <button class:active={activeTab === 'firmware'} onclick={() => activeTab = 'firmware'}>↥ <span>Firmware</span></button>
    <div class="sidebar-bottom">
      <div class="device-mini"><span class:online={connected} class="dot"></span><div><b>{connected ? (device?.name || 'Cgotchi') : 'No device connected'}</b><small>{connected ? 'BLE CONNECTED' : 'DEVICE OFFLINE'}</small></div></div>
      <small class="version">PORTAL PREVIEW · 0.1.0</small>
    </div>
  </aside>

  <main>
    <header>
      <div><span class="eyebrow">DEVICE MANAGEMENT</span><h1>{activeTab === 'overview' ? 'Your workspace' : activeTab === 'apps' ? 'App library' : 'Firmware center'}</h1></div>
      {#if connected}
        <button class="connect connected" onclick={disconnectDevice}><span class="dot online"></span> {device?.name || 'Cgotchi'} · Disconnect</button>
      {:else}
        <button class="connect" disabled={connecting} onclick={connectDevice}>{connecting ? 'Connecting…' : '＋ Connect Cgotchi'}</button>
      {/if}
    </header>

    {#if error}<div class="notice"><b>Heads up</b><span>{error}</span><button onclick={() => error = ''}>×</button></div>{/if}

    {#if activeTab === 'overview'}
      <section class="hero">
        <div class="hero-copy"><span class="pill">CHEEKO GOTCHI ECOSYSTEM</span><h2>Your desk companion.<br /><span>One control center.</span></h2><p>Connect your Cgotchi to manage apps, inspect device status and keep firmware up to date.</p><button class="primary" onclick={connectDevice} disabled={connecting}>{connecting ? 'Waiting for device…' : connected ? 'Device connected' : 'Connect your Cgotchi'} <span>↗</span></button></div>
        <div class="orb"><div class="orb-ring"></div><div class="orb-face"><span>◡</span><i>••</i></div><div class="orb-caption">CGOTCHI / 01</div></div>
      </section>
      <div class="section-head"><div><span class="eyebrow">AT A GLANCE</span><h2>Device overview</h2></div><span class="muted">Live connection status</span></div>
      <div class="stats">
        <article><span class="stat-icon">◉</span><small>DEVICE</small><strong>{connected ? (device?.name || 'Cgotchi') : 'Not connected'}</strong><span class="muted">{connected ? 'Bluetooth link active' : 'Connect to get started'}</span></article>
        <article><span class="stat-icon">▦</span><small>INSTALLED APPS</small><strong>—</strong><span class="muted">Waiting for device protocol</span></article>
        <article><span class="stat-icon">↥</span><small>FIRMWARE</small><strong>—</strong><span class="muted">Version unavailable</span></article>
      </div>
      <div class="section-head"><div><span class="eyebrow">GET STARTED</span><h2>Manage your companion</h2></div></div>
      <div class="action-grid">
        <button class="action-card" onclick={() => activeTab = 'apps'}><span>▦</span><b>Explore apps</b><small>Discover apps built for Cgotchi.</small><i>→</i></button>
        <button class="action-card" onclick={() => activeTab = 'firmware'}><span>↥</span><b>Firmware updates</b><small>Review compatible firmware releases.</small><i>→</i></button>
      </div>
    {:else if activeTab === 'apps'}
      <section class="empty-state"><div class="empty-icon">▦</div><span class="eyebrow">APP CATALOG</span><h2>Your next favorite app starts here.</h2><p>No apps have been published to this repository yet. App listings will appear here when manifests and signed packages are added to the catalog.</p><span class="muted">INSTALLATION WILL REQUIRE A COMPATIBLE CGOTCHI APP RUNTIME.</span></section>
    {:else}
      <section class="empty-state"><div class="empty-icon">↥</div><span class="eyebrow">FIRMWARE CHANNEL</span><h2>Firmware, handled safely.</h2><p>No firmware releases are published yet. The portal will list releases matched to your Cgotchi hardware revision and current firmware API level.</p><div class="capabilities"><span class:yes={serialSupported}>Web Serial {serialSupported ? 'available' : 'unavailable'}</span><span>Wi-Fi OTA · firmware support required</span></div><button class="secondary" onclick={openFlasher}>Check flashing support</button></section>
    {/if}

    <footer><span>© 2026 SAMOCHI</span><span>BUILT FOR YOUR CGOTCHI <b>●</b></span></footer>
  </main>
</div>