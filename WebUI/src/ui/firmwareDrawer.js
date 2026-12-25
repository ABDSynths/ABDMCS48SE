/**
 * ABDMCS48SE -- ui/firmwareDrawer.js
 * Shared createDrawer for Workspace, Firmware loading and the ROM converter.
 */

import { createDrawer } from '@abdsynths/shared/components';
import { buildRomConverterSection, wireRomConverter } from './romConverter.js';

export function createFirmwareDrawer({ callNative, notices, t, refresh } = {}) {
  const drawer = createDrawer({
    id: 'firmware-drawer',
    title: t('drawer.title'),
    badge: 'MCS-48',
  });

  drawer.body.innerHTML = `
    <div class="drawer-section">
      <h3 class="drawer-section-title" data-i18n="drawer.wsTitle">${t('drawer.wsTitle')}</h3>
      <p class="drawer-hint" data-i18n="drawer.wsHint">${t('drawer.wsHint')}</p>
      <div class="drawer-field-row">
        <input type="text" id="dw-ws-path" class="drawer-input" readonly placeholder="${t('drawer.wsPlaceholder')}" data-i18n-placeholder="drawer.wsPlaceholder">
        <button type="button" id="dw-ws-browse" class="btn btn-sm" data-i18n="drawer.wsBrowseBtn">${t('drawer.wsBrowseBtn')}</button>
      </div>
    </div>

    <div class="drawer-section">
      <h3 class="drawer-section-title" data-i18n="drawer.fwTitle">${t('drawer.fwTitle')}</h3>
      <p class="drawer-hint" data-i18n="drawer.fwHint">${t('drawer.fwHint')}</p>
      <div class="drawer-field-row">
        <select id="dw-fw-select" class="drawer-select"></select>
        <button type="button" id="dw-fw-load" class="btn btn-sm btn-primary" data-i18n="drawer.fwLoadBtn">${t('drawer.fwLoadBtn')}</button>
      </div>
    </div>

    ${buildRomConverterSection(t)}
  `;

  const el = (id) => document.getElementById(id);

  el('dw-ws-browse')?.addEventListener('click', async () => {
    try {
      const res = await callNative('browseWorkspaceFolder');
      if (res === 'cancelado') return;
      const data = typeof res === 'string' ? JSON.parse(res) : res;
      if (el('dw-ws-path')) el('dw-ws-path').value = data?.path || '';
      await refreshWorkspace();
    } catch (error) {
      notices.error(error);
    }
  });

  el('dw-fw-load')?.addEventListener('click', async () => {
    const selected = el('dw-fw-select')?.value;
    if (!selected) return;
    const error = await callNative('loadFirmware', selected);
    if (error) {
      notices.error(error);
      return;
    }
    notices.success(t('drawer.msgFirmwareLoaded', { name: selected }));
    await refresh?.();
  });

  async function refreshWorkspace() {
    try {
      const ws = await callNative('getWorkspaceFolder');
      const wsData = typeof ws === 'string' ? JSON.parse(ws) : ws;
      if (el('dw-ws-path')) el('dw-ws-path').value = wsData?.path || '';

      const roms = await callNative('listRomFiles');
      const romData = typeof roms === 'string' ? JSON.parse(roms) : roms;
      const files = Array.isArray(romData?.files) ? romData.files : [];
      const select = el('dw-rom-select-existing');
      if (!select) return;
      select.innerHTML = '';
      const empty = document.createElement('option');
      empty.value = '';
      empty.textContent = files.length ? t('drawer.romSelectPrompt') : t('drawer.romSelectEmpty');
      select.appendChild(empty);
      for (const file of files) {
        const option = document.createElement('option');
        option.value = file;
        option.textContent = String(file).split(/[\\/]/).pop();
        select.appendChild(option);
      }
    } catch (error) {
      console.warn('Workspace refresh failed:', error);
    }
  }

  wireRomConverter({ callNative, notices, t, refresh });

  return {
    drawer,
    refresh: refreshWorkspace,
    open: () => {
      void refreshWorkspace();
      drawer.open();
    },
    setLocale: () => drawer.setHeader?.({ title: t('drawer.title'), badge: 'MCS-48' }),
    destroy: () => drawer.destroy?.(),
  };
}
