import { createHash } from 'node:crypto';
import { readFile, stat } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const scriptDir = path.dirname(fileURLToPath(import.meta.url));
const portalDir = path.resolve(scriptDir, '..');
const repoDir = path.resolve(portalDir, '..');
const catalogPath = path.join(repoDir, 'catalog', 'apps.json');

export async function validateAppCatalog() {
  const catalog = JSON.parse(await readFile(catalogPath, 'utf8'));
  if (catalog.schemaVersion !== 1 || !Array.isArray(catalog.apps)) {
    throw new Error('catalog/apps.json must use schemaVersion 1 and contain an apps array.');
  }

  const ids = new Set();
  for (const app of catalog.apps) {
    if (!app || typeof app !== 'object') throw new Error('Catalog contains an invalid app entry.');
    if (typeof app.id !== 'string' || !/^[a-z0-9]+(?:[.-][a-z0-9]+)*$/.test(app.id)) {
      throw new Error('Catalog contains an invalid app ID.');
    }
    if (ids.has(app.id)) throw new Error(`Duplicate app ID: ${app.id}`);
    ids.add(app.id);

    if (typeof app.version !== 'string' || !/^\d+\.\d+\.\d+(?:[-+][0-9A-Za-z.-]+)?$/.test(app.version)) {
      throw new Error(`Invalid version for ${app.id}.`);
    }
    if (!Number.isSafeInteger(app.sizeBytes) || app.sizeBytes <= 0) {
      throw new Error(`Invalid bundle size for ${app.id}.`);
    }
    if (typeof app.sha256 !== 'string' || !/^[a-f0-9]{64}$/i.test(app.sha256)) {
      throw new Error(`Invalid SHA-256 digest for ${app.id}.`);
    }
    if (typeof app.bundle !== 'string' || app.bundle.includes('\\') || app.bundle.split('/').includes('..')) {
      throw new Error(`Invalid bundle path for ${app.id}.`);
    }
    const expectedPrefix = `apps/${app.id}/`;
    if (!app.bundle.startsWith(expectedPrefix)) {
      throw new Error(`Bundle for ${app.id} must live under ${expectedPrefix}.`);
    }

    const appDir = path.join(repoDir, 'apps', app.id);
    const manifest = JSON.parse(await readFile(path.join(appDir, 'app.json'), 'utf8'));
    const release = JSON.parse(await readFile(path.join(appDir, 'release.json'), 'utf8'));
    if (manifest.package_type !== 'app' || manifest.version !== app.version || manifest.core_abi !== app.coreAbi) {
      throw new Error(`App manifest does not match catalog metadata for ${app.id}.`);
    }
    if (release.schema_version !== 1 || release.app_id !== app.id ||
        release.version !== app.version || release.target !== app.target ||
        release.size_bytes !== app.sizeBytes ||
        release.sha256?.toLowerCase() !== app.sha256.toLowerCase()) {
      throw new Error(`Release manifest does not match catalog metadata for ${app.id}.`);
    }

    const expectedArtifact = path.posix.join('apps', app.id, release.artifact || '');
    if (expectedArtifact !== app.bundle) {
      throw new Error(`Catalog bundle path does not match release.json for ${app.id}.`);
    }
    const artifactPath = path.resolve(repoDir, ...app.bundle.split('/'));
    const relativeArtifact = path.relative(appDir, artifactPath);
    if (relativeArtifact.startsWith('..') || path.isAbsolute(relativeArtifact)) {
      throw new Error(`Bundle path escapes the app package for ${app.id}.`);
    }

    let bytes;
    try {
      bytes = await readFile(artifactPath);
    } catch {
      throw new Error(`Missing app bundle: ${app.bundle}. Restore the release artifact before publishing.`);
    }
    const fileInfo = await stat(artifactPath);
    if (!fileInfo.isFile() || bytes.length !== app.sizeBytes) {
      throw new Error(`Bundle size mismatch for ${app.id}: expected ${app.sizeBytes}, got ${bytes.length}.`);
    }
    if (bytes.subarray(0, 7).toString('ascii') !== 'MPXBNDL' || bytes[7] !== 0) {
      throw new Error(`Bundle for ${app.id} does not have the MicroPixel MPXBNDL signature.`);
    }
    const digest = createHash('sha256').update(bytes).digest('hex');
    if (digest.toLowerCase() !== app.sha256.toLowerCase()) {
      throw new Error(`Bundle SHA-256 mismatch for ${app.id}.`);
    }
    console.log(`Validated ${app.id} ${app.version}: ${bytes.length} bytes, SHA-256 OK.`);
  }

  console.log(`Validated ${catalog.apps.length} catalog app(s).`);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  await validateAppCatalog();
}
