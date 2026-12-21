export type CgotchiAppDescriptor = {
  appId: string;
  displayName: string;
  sizeBytes: number;
  active: boolean;
  lifecycle: string;
  sha256?: string;
  version?: string | null;
};

type SerialReader = ReadableStreamDefaultReader<Uint8Array>;
type SerialWriter = WritableStreamDefaultWriter<Uint8Array>;
type SerialPortLike = {
  readable: ReadableStream<Uint8Array> | null;
  writable: WritableStream<Uint8Array> | null;
  open(options: { baudRate: number }): Promise<void>;
  close(): Promise<void>;
  setSignals?(signals: { dataTerminalReady?: boolean; requestToSend?: boolean }): Promise<void>;
  getInfo?(): { usbVendorId?: number; usbProductId?: number };
};
type SerialApi = { requestPort(options?: { filters?: Array<{ usbVendorId?: number; usbProductId?: number }> }): Promise<SerialPortLike> };

const encoder = new TextEncoder();
const decoder = new TextDecoder();
function bytesToBase64(bytes: Uint8Array): string {
  let binary = '';
  for (let i = 0; i < bytes.length; i += 0x8000) {
    binary += String.fromCharCode(...bytes.subarray(i, Math.min(i + 0x8000, bytes.length)));
  }
  return btoa(binary);
}

function hex(bytes: ArrayBuffer): string {
  return [...new Uint8Array(bytes)].map(value => value.toString(16).padStart(2, '0')).join('');
}

export class CgotchiUsbClient {
  private port: SerialPortLike;
  private reader: SerialReader;
  private writer: SerialWriter;
  private closed = false;
  private nextRequestId = 1;
  private receiveBuffer = '';
  private lines: string[] = [];
  private waiters: Array<{ resolve: (line: string) => void; reject: (error: Error) => void }> = [];
  private readTask: Promise<void>;
  private chunkSize = 3072;

  private constructor(port: SerialPortLike) {
    this.port = port;
    if (!port.readable || !port.writable) throw new Error('The selected USB port does not expose readable and writable streams.');
    this.reader = port.readable.getReader();
    this.writer = port.writable.getWriter();
    this.readTask = this.readLoop();
  }

  static async connect(): Promise<CgotchiUsbClient> {
    const serial = (navigator as Navigator & { serial?: SerialApi }).serial;
    if (!serial) throw new Error('Web Serial is unavailable. Use desktop Chrome or Edge over HTTPS.');
    const port = await serial.requestPort();
    await port.open({ baudRate: 115200 });
    try {
      await port.setSignals?.({ dataTerminalReady: true, requestToSend: true });
      await port.setSignals?.({ dataTerminalReady: false, requestToSend: false });
      const client = new CgotchiUsbClient(port);
      let helloLine = '';
      let handshakeError: Error | null = null;
      const deadline = Date.now() + 20000;
      while (!helloLine && Date.now() < deadline) {
        try {
          helloLine = await client.request('HELLO', '', Math.min(2000, Math.max(100, deadline - Date.now())));
        } catch (error) {
          const reason = error instanceof Error ? error : new Error('USB handshake failed.');
          if (!reason.message.toLowerCase().includes('timed out')) {
            await client.disconnect();
            throw reason;
          }
          handshakeError = reason;
        }
      }
      if (!helloLine) {
        await client.disconnect();
        throw handshakeError ?? new Error('The Cgotchi device did not answer the USB handshake.');
      }
      const hello = helloLine.split(/\s+/);
      if (hello.length !== 4 || hello[0] !== 'HELLO' || hello[1] !== '1') {
        await client.disconnect();
        throw new Error('The selected device did not return a compatible Cgotchi USB handshake.');
      }
      const deviceChunkSize = Number(hello[2]);
      if (!Number.isSafeInteger(deviceChunkSize) || deviceChunkSize < 1) {
        await client.disconnect();
        throw new Error('The Cgotchi device returned an invalid USB chunk size.');
      }
      client.chunkSize = Math.min(3072, deviceChunkSize);
      return client;
    } catch (error) {
      try { await port.close(); } catch { /* already closed */ }
      throw error;
    }
  }

  private async readLoop(): Promise<void> {
    try {
      while (!this.closed) {
        const { value, done } = await this.reader.read();
        if (done) break;
        if (!value) continue;
        this.receiveBuffer += decoder.decode(value, { stream: true });
        let newline = this.receiveBuffer.indexOf('\n');
        while (newline >= 0) {
          const line = this.receiveBuffer.slice(0, newline).replace(/\r$/, '');
          this.receiveBuffer = this.receiveBuffer.slice(newline + 1);
          const waiter = this.waiters.shift();
          if (waiter) waiter.resolve(line);
          else this.lines.push(line);
          newline = this.receiveBuffer.indexOf('\n');
        }
      }
    } catch (error) {
      if (!this.closed) {
        const failure = error instanceof Error ? error : new Error('USB read failed.');
        for (const waiter of this.waiters.splice(0)) waiter.reject(failure);
      }
    }
  }

  private async readLine(timeoutMs: number): Promise<string> {
    if (this.lines.length) return this.lines.shift()!;
    return new Promise((resolve, reject) => {
      let timer = 0;
      const waiter = {
        resolve: (line: string) => { window.clearTimeout(timer); resolve(line); },
        reject: (error: Error) => { window.clearTimeout(timer); reject(error); }
      };
      timer = window.setTimeout(() => {
        const index = this.waiters.indexOf(waiter);
        if (index >= 0) this.waiters.splice(index, 1);
        reject(new Error('Timed out waiting for the Cgotchi USB response.'));
      }, timeoutMs);
      this.waiters.push(waiter);
    });
  }

  private allocateRequestId(): number {
    const id = this.nextRequestId;
    this.nextRequestId = this.nextRequestId >= 0xffffffff ? 1 : this.nextRequestId + 1;
    return id;
  }

  private async send(id: number, operation: string, args = ''): Promise<void> {
    const line = `MPX1 ${id} ${operation}${args ? ' ' + args : ''}\n`;
    await this.writer.write(encoder.encode(line));
  }

  private async response(id: number, timeoutMs = 300000): Promise<string> {
    const prefix = `MPX1 ${id} `;
    const deadline = Date.now() + timeoutMs;
    while (Date.now() < deadline) {
      const line = await this.readLine(Math.max(1, deadline - Date.now()));
      if (!line.startsWith(prefix)) continue;
      const remainder = line.slice(prefix.length);
      const separator = remainder.indexOf(' ');
      if (separator < 0) throw new Error('Malformed Cgotchi USB response.');
      const status = remainder.slice(0, separator);
      const detail = remainder.slice(separator + 1);
      if (status === 'ERROR') throw new Error(detail);
      if (status !== 'OK') throw new Error('Unknown Cgotchi USB response status: ' + status);
      return detail;
    }
    throw new Error('Timed out waiting for the Cgotchi USB response.');
  }

  async request(operation: string, args = '', timeoutMs = 300000): Promise<string> {
    const id = this.allocateRequestId();
    await this.send(id, operation, args);
    return this.response(id, timeoutMs);
  }

  async listApps(): Promise<CgotchiAppDescriptor[]> {
    const apps: CgotchiAppDescriptor[] = [];
    let offset = 0;
    let count: number | null = null;
    while (count === null || offset < count) {
      const fields = (await this.request('APP_LIST', String(offset))).split(/\s+/);
      if (fields.length < 6 || fields[0] !== 'APP_LIST') throw new Error('The device returned a malformed app inventory.');
      const nextOffset = Number(fields[1]);
      const currentCount = Number(fields[2]);
      const storeUsed = Number(fields[3]);
      const storeTotal = Number(fields[4]);
      const pageCount = Number(fields[5]);
      if (![nextOffset, currentCount, storeUsed, storeTotal, pageCount].every(Number.isSafeInteger) ||
          pageCount !== fields.length - 6 || nextOffset < offset ||
          nextOffset > currentCount || (nextOffset === offset && offset < currentCount)) {
        throw new Error('The device returned inconsistent app inventory pagination.');
      }
      if (count !== null && currentCount !== count) throw new Error('The installed app inventory changed during the read.');
      count = currentCount;
      for (const entry of fields.slice(6)) {
        const parts = entry.split(',');
        if (parts.length < 5 || parts.length > 7) throw new Error('The device returned a malformed app descriptor.');
        let displayName: string;
        try { displayName = new TextDecoder().decode(Uint8Array.from(atob(parts[2]), char => char.charCodeAt(0))); } catch { throw new Error('The device returned an invalid app name.'); }
        const app: CgotchiAppDescriptor = {
          appId: parts[0],
          sizeBytes: Number(parts[1]),
          displayName,
          active: parts[3] === '1',
          lifecycle: parts[4]
        };
        if (parts[5]) app.sha256 = parts[5].toLowerCase();
        if (parts.length === 7) app.version = parts[6] || null;
        apps.push(app);
      }
      offset = nextOffset;
      if (offset === count) break;
    }
    return apps;
  }

  async install(appId: string, bytes: Uint8Array, expectedSha256: string, onProgress: (percent: number) => void): Promise<void> {
    const digest = hex(await crypto.subtle.digest('SHA-256', bytes.slice().buffer as ArrayBuffer));
    if (digest.toLowerCase() !== expectedSha256.toLowerCase()) throw new Error('Downloaded app bundle failed SHA-256 verification. Installation was blocked.');
    const id = this.allocateRequestId();
    await this.send(id, 'APP_INSTALL_BEGIN', `${appId} ${bytes.length} ${digest}`);
    const ready = (await this.response(id)).split(/\s+/);
    if (ready.length !== 2 || ready[0] !== 'INSTALL_READY') throw new Error('Device rejected the app installation session.');
    const deviceChunkSize = Number(ready[1]);
    if (!Number.isSafeInteger(deviceChunkSize) || deviceChunkSize < 1) {
      throw new Error('Device returned an invalid app installation chunk size.');
    }
    const chunkSize = Math.min(this.chunkSize, deviceChunkSize);
    onProgress(0);
    try {
      for (let offset = 0; offset < bytes.length; offset += chunkSize) {
        const chunk = bytes.subarray(offset, Math.min(offset + chunkSize, bytes.length));
        await this.send(id, 'APP_INSTALL_CHUNK', `${offset} ${bytesToBase64(chunk)}`);
        const ack = await this.response(id);
        const expected = offset + chunk.length;
        if (ack !== `INSTALL_CHUNK ${expected}`) throw new Error('Device acknowledged an unexpected app installation offset.');
        onProgress(Math.min(99, Math.floor(expected * 99 / bytes.length)));
      }
      await this.send(id, 'APP_INSTALL_COMMIT');
      const result = (await this.response(id)).split(/\s+/, 2);
      if (result[0] !== 'RESULT') throw new Error('Device returned an unexpected app installation result.');
      onProgress(100);
    } catch (error) {
      try { await this.send(id, 'APP_INSTALL_ABORT'); } catch { /* session may already be closed */ }
      throw error;
    }
  }

  async startApp(appId: string): Promise<void> {
    const result = (await this.request('APP_START', appId)).split(/\s+/, 2);
    if (result[0] !== 'RESULT') throw new Error('Device returned an unexpected app start result.');
  }

  async disconnect(): Promise<void> {
    if (this.closed) return;
    this.closed = true;
    try { await this.reader.cancel(); } catch { /* disconnected */ }
    try { this.reader.releaseLock(); } catch { /* already released */ }
    try { await this.writer.close(); } catch { /* disconnected */ }
    try { this.writer.releaseLock(); } catch { /* already released */ }
    try { await this.readTask; } catch { /* reader stopped */ }
    try { await this.port.close(); } catch { /* already closed */ }
  }
}
