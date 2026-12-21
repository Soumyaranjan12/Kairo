import { access, cp, mkdir, readdir, rm } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { validateAppCatalog } from './validate-app-catalog.mjs';

const scriptDir = path.dirname(fileURLToPath(import.meta.url));
const portalDir = path.resolve(scriptDir, '..');
const repoDir = path.resolve(portalDir, '..');
const appsDir = path.join(repoDir, 'apps');
const catalogSource = path.join(repoDir, 'catalog', 'apps.json');
const publicDir = path.join(portalDir, 'public');
const publicAppsDir = path.join(publicDir, 'apps');
const publicCatalogDir = path.join(publicDir, 'catalog');

await validateAppCatalog();
await mkdir(publicCatalogDir, { recursive: true });
await mkdir(publicAppsDir, { recursive: true });
await cp(catalogSource, path.join(publicCatalogDir, 'apps.json'));
await rm(publicAppsDir, { recursive: true, force: true });
await mkdir(publicAppsDir, { recursive: true });

for (const entry of await readdir(appsDir, { withFileTypes: true })) {
  if (!entry.isDirectory()) continue;
  const source = path.join(appsDir, entry.name);
  try {
    await access(path.join(source, 'app.json'));
  } catch {
    continue;
  }
  await cp(source, path.join(publicAppsDir, entry.name), { recursive: true, force: true });
  console.log('Published app assets:', entry.name);
}

console.log('Synchronized validated catalog and app release assets into portal/public.');
