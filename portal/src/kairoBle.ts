export const KAIRO_SERVICE = '7d4a0001-8b2e-4a5d-9c61-6b2f4b3a0001';
const INFO_UUID = '7d4a0002-8b2e-4a5d-9c61-6b2f4b3a0001';
const STATUS_UUID = '7d4a0003-8b2e-4a5d-9c61-6b2f4b3a0001';
const COMMAND_UUID = '7d4a0004-8b2e-4a5d-9c61-6b2f4b3a0001';
const RESPONSE_UUID = '7d4a0005-8b2e-4a5d-9c61-6b2f4b3a0001';

type Characteristic = {
  readValue(): Promise<DataView>;
  writeValueWithResponse(value: BufferSource): Promise<void>;
  startNotifications(): Promise<Characteristic>;
  addEventListener(type: 'characteristicvaluechanged', listener: (event: Event) => void): void;
  value?: DataView;
};
type Service = { getCharacteristic(uuid: string): Promise<Characteristic> };
type GattServer = {
  connect(): Promise<GattServer>;
  disconnect(): void;
  getPrimaryService(uuid: string): Promise<Service>;
};
export type KairoDevice = {
  id: string;
  name?: string;
  gatt?: GattServer;
  addEventListener(type: string, listener: () => void): void;
};
type BluetoothApi = { requestDevice(options: {
  filters: Array<{ namePrefix: string }>;
  optionalServices: string[];
}): Promise<KairoDevice> };

export type KairoInfo = { protocol?: number; model?: string; hardware?: string; firmware?: string };
export type KairoStatus = { state?: string; display?: string; touch?: string; motion?: string; audio?: string; battery_available?: boolean; battery_percent?: number | null; battery_mv?: number | null };
export type KairoAppList = { apps: string[] };

export class KairoBleClient {
  private device: KairoDevice;
  private server: GattServer;
  private command!: Characteristic;
  private response!: Characteristic;
  private requestId = 0;
  private pending = new Map<number, { opcode: number; resolve: (value: string) => void; reject: (reason: Error) => void; timer: ReturnType<typeof setTimeout> }>();
  private decoder = new TextDecoder();

  private constructor(device: KairoDevice, server: GattServer) {
    this.device = device;
    this.server = server;
  }

  static async connect(): Promise<KairoBleClient> {
    const api = (navigator as Navigator & { bluetooth?: BluetoothApi }).bluetooth;
    if (!api) throw new Error('Web Bluetooth is unavailable. Use Chrome or Edge over HTTPS.');
    const device = await api.requestDevice({ filters: [{ namePrefix: 'Kairo' }], optionalServices: [KAIRO_SERVICE] });
    if (!device.gatt) throw new Error('The selected device does not expose Bluetooth GATT.');
    const server = await device.gatt.connect();
    try {
      const service = await server.getPrimaryService(KAIRO_SERVICE);
      const client = new KairoBleClient(device, server);
      client.command = await service.getCharacteristic(COMMAND_UUID);
      client.response = await service.getCharacteristic(RESPONSE_UUID);
      await client.response.startNotifications();
      client.response.addEventListener('characteristicvaluechanged', () => client.onResponse(client.response.value));
      return client;
    } catch (error) {
      server.disconnect();
      throw error;
    }
  }

  get name(): string { return this.device.name || 'Kairo-Cheeko'; }
  get id(): string { return this.device.id; }
  onDisconnect(listener: () => void): void { this.device.addEventListener('gattserverdisconnected', listener); }
  disconnect(): void {
    for (const [id, entry] of this.pending) {
      clearTimeout(entry.timer);
      entry.reject(new Error('Bluetooth connection closed.'));
      this.pending.delete(id);
    }
    this.server.disconnect();
  }

  private async readEncrypted(uuid: string): Promise<DataView> {
    const service = await this.server.getPrimaryService(KAIRO_SERVICE);
    const characteristic = await service.getCharacteristic(uuid);
    let lastError: unknown;
    // NimBLE may still be completing LE Secure Connections immediately after connect.
    for (let attempt = 0; attempt < 6; attempt++) {
      try {
        return await characteristic.readValue();
      } catch (error) {
        lastError = error;
        if (attempt === 5) break;
        await new Promise(resolve => setTimeout(resolve, 250 * (attempt + 1)));
      }
    }
    throw new Error(lastError instanceof Error
      ? `Encrypted device read failed after pairing retries: ${lastError.message}`
      : 'Encrypted device read failed. Confirm Bluetooth pairing and retry.');
  }

  async readInfo(): Promise<KairoInfo> {
    return JSON.parse(this.decoder.decode(await this.readEncrypted(INFO_UUID))) as KairoInfo;
  }
  async readStatus(): Promise<KairoStatus> {
    return JSON.parse(this.decoder.decode(await this.readEncrypted(STATUS_UUID))) as KairoStatus;
  }
  async listApps(): Promise<KairoAppList> {
    return JSON.parse(await this.request(4, new Uint8Array())) as KairoAppList;
  }
  async runApp(appId: string): Promise<{ accepted: boolean; reason?: string }> {
    if (!/^[a-zA-Z0-9_-]{1,32}$/.test(appId)) throw new Error('Invalid app identifier.');
    return JSON.parse(await this.request(5, new TextEncoder().encode(appId))) as { accepted: boolean; reason?: string };
  }
  async ping(): Promise<{ ok: boolean }> {
    return JSON.parse(await this.request(1, new Uint8Array())) as { ok: boolean };
  }
  async syncTime(epochSeconds: number): Promise<{ ok: boolean; op: string }> {
    if (!Number.isSafeInteger(epochSeconds) || epochSeconds < 1704067200 || epochSeconds > 4102444800) {
      throw new Error('Invalid clock value.');
    }
    const payload = new Uint8Array(4);
    new DataView(payload.buffer).setUint32(0, epochSeconds, true);
    return JSON.parse(await this.request(8, payload)) as { ok: boolean; op: string };
  }

  private async request(opcode: number, payload: Uint8Array): Promise<string> {
    if (payload.length > 96) throw new Error('Command payload exceeds protocol limit.');
    const id = (++this.requestId) & 0xffff;
    const frame = new Uint8Array(6 + payload.length);
    frame[0] = 1; frame[1] = opcode; frame[2] = id & 0xff; frame[3] = id >>> 8;
    frame[4] = payload.length & 0xff; frame[5] = payload.length >>> 8; frame.set(payload, 6);
    const result = new Promise<string>((resolve, reject) => {
      const timer = setTimeout(() => { this.pending.delete(id); reject(new Error('Device command timed out.')); }, 8000);
      this.pending.set(id, { opcode, resolve, reject, timer });
    });
    try {
      await this.command.writeValueWithResponse(frame);
    } catch (error) {
      const entry = this.pending.get(id);
      if (entry) { clearTimeout(entry.timer); this.pending.delete(id); entry.reject(error instanceof Error ? error : new Error('BLE write failed.')); }
    }
    return result;
  }

  private onResponse(value?: DataView): void {
    if (!value || value.byteLength < 6) return;
    const bytes = new Uint8Array(value.buffer, value.byteOffset, value.byteLength);
    if (bytes[0] !== 1 || (bytes[1] & 0x80) === 0) return;
    const id = bytes[2] | (bytes[3] << 8);
    const length = bytes[4] | (bytes[5] << 8);
    if (length !== bytes.length - 6) return;
    const entry = this.pending.get(id);
    if (!entry || bytes[1] !== (entry.opcode | 0x80)) return;
    clearTimeout(entry.timer); this.pending.delete(id);
    const payload = this.decoder.decode(bytes.slice(6));
    try {
      const parsed = JSON.parse(payload) as { accepted?: boolean; reason?: string };
      if (parsed.accepted === false) entry.reject(new Error(parsed.reason || 'Device rejected the command.'));
      else entry.resolve(payload);
    } catch { entry.reject(new Error('Device returned an invalid response.')); }
  }
}
