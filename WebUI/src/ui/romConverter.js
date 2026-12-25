/**
 * ABDMCS48SE -- ui/romConverter.js
 * ROM to package converter section for the Firmware and ROMs drawer.
 */

export function buildRomConverterSection(t) {
  return `
    <div class="drawer-section">
      <h3 class="drawer-section-title" data-i18n="drawer.romConverterTitle">${t('drawer.romConverterTitle')}</h3>
      <p class="drawer-hint" data-i18n="drawer.romConverterHint">${t('drawer.romConverterHint')}</p>

      <div class="drawer-field">
        <label for="dw-rom-path" class="drawer-label" data-i18n="drawer.romFileLabel">${t('drawer.romFileLabel')}</label>
        <div class="drawer-field-row">
          <input type="text" id="dw-rom-path" class="drawer-input" placeholder="${t('drawer.romPlaceholder')}" data-i18n-placeholder="drawer.romPlaceholder">
          <button type="button" id="dw-rom-browse" class="btn btn-sm" data-i18n="drawer.romBrowseBtn">${t('drawer.romBrowseBtn')}</button>
        </div>
      </div>

      <div class="drawer-field">
        <label for="dw-rom-select-existing" class="drawer-label" data-i18n="drawer.romExistingLabel">${t('drawer.romExistingLabel')}</label>
        <select id="dw-rom-select-existing" class="drawer-select">
          <option value="">${t('drawer.romSelectPrompt')}</option>
        </select>
      </div>

      <div class="drawer-field-grid">
        <div class="drawer-field">
          <label for="dw-pkg-id" class="drawer-label" data-i18n="drawer.pkgIdLabel">${t('drawer.pkgIdLabel')}</label>
          <input type="text" id="dw-pkg-id" class="drawer-input" placeholder="${t('drawer.pkgIdPlaceholder')}" data-i18n-placeholder="drawer.pkgIdPlaceholder">
        </div>
        <div class="drawer-field">
          <label for="dw-pkg-name" class="drawer-label" data-i18n="drawer.pkgNameLabel">${t('drawer.pkgNameLabel')}</label>
          <input type="text" id="dw-pkg-name" class="drawer-input" placeholder="${t('drawer.pkgNamePlaceholder')}" data-i18n-placeholder="drawer.pkgNamePlaceholder">
        </div>
      </div>

      <div class="drawer-field-grid">
        <div class="drawer-field">
          <label for="dw-pkg-cpu" class="drawer-label" data-i18n="drawer.pkgCpuLabel">${t('drawer.pkgCpuLabel')}</label>
          <select id="dw-pkg-cpu" class="drawer-select">
            <option value="8048">Intel 8048 (1K ROM / 64B RAM)</option>
            <option value="8049" selected>Intel 8049 (2K ROM / 128B RAM)</option>
            <option value="8748">Intel 8748 (1K EPROM)</option>
            <option value="8035">Intel 8035 (ROM externa)</option>
          </select>
        </div>
        <div class="drawer-field">
          <label for="dw-pkg-clock" class="drawer-label" data-i18n="drawer.pkgClockLabel">${t('drawer.pkgClockLabel')}</label>
          <input type="number" id="dw-pkg-clock" class="drawer-input" value="6000000" step="100000">
        </div>
      </div>

      <div class="drawer-field">
        <label for="dw-pkg-author" class="drawer-label" data-i18n="drawer.pkgAuthorLabel">${t('drawer.pkgAuthorLabel')}</label>
        <input type="text" id="dw-pkg-author" class="drawer-input" placeholder="${t('drawer.pkgAuthorPlaceholder')}" data-i18n-placeholder="drawer.pkgAuthorPlaceholder">
      </div>

      <div class="drawer-actions">
        <button type="button" id="dw-pkg-generate" class="btn btn-primary btn-block" data-i18n="drawer.pkgGenerateBtn">${t('drawer.pkgGenerateBtn')}</button>
      </div>

      <div id="dw-status" class="drawer-status" hidden></div>
    </div>
  `;
}

export function wireRomConverter({ callNative, notices, t, refresh }) {
  const el = (id) => document.getElementById(id);

  const fillFromPath = (path) => {
    if (!path) return;
    const base = String(path).split(/[\\/]/).pop().replace(/\.[^/.]+$/, '');
    const nameInput = el('dw-pkg-name');
    const idInput = el('dw-pkg-id');
    if (nameInput && !nameInput.value) nameInput.value = base;
    if (idInput && !idInput.value) idInput.value = base.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
  };

  // El build CLAP no tiene dialogo nativo de ficheros: se elige con un input
  // del propio WebView y se envia en base64 al puente, que guarda la ROM en el
  // workspace y devuelve la ruta con listRomFiles.
  const toBase64 = (bytes) => {
    let binary = '';
    for (let i = 0; i < bytes.length; i++) binary += String.fromCharCode(bytes[i]);
    return btoa(binary);
  };

  el('dw-rom-browse')?.addEventListener('click', () => {
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = '.bin,.rom,.hex';
    input.onchange = async (event) => {
      const file = event.target.files?.[0];
      if (!file) return;
      try {
        const bytes = new Uint8Array(await file.arrayBuffer());
        const error = await callNative('loadRawRomData', file.name, toBase64(bytes));
        if (error && typeof error === 'string' && error.length > 0) throw new Error(error);
        const list = await callNative('listRomFiles');
        const data = typeof list === 'string' ? JSON.parse(list) : list;
        const stem = file.name.replace(/\.[^/.]+$/, '').toLowerCase();
        const stored = (data?.files || []).find((path) => String(path).toLowerCase().endsWith(`/${stem}.rom`));
        const path = stored || file.name;
        if (el('dw-rom-path')) el('dw-rom-path').value = path;
        fillFromPath(path);
        notices.success(t('messages.dropRomSuccess', { name: file.name }));
        await refresh?.();
      } catch (error) {
        notices.error(error?.message || error);
      }
    };
    input.click();
  });

  el('dw-rom-select-existing')?.addEventListener('change', (event) => {
    const value = event.target.value;
    if (!value) return;
    if (el('dw-rom-path')) el('dw-rom-path').value = value;
    fillFromPath(value);
  });

  el('dw-pkg-generate')?.addEventListener('click', async () => {
    const status = el('dw-status');
    const show = (message, isError) => {
      if (!status) return;
      status.textContent = message;
      status.className = `drawer-status ${isError ? 'drawer-status-error' : 'drawer-status-success'}`;
      status.hidden = !message;
      if (!isError && message) setTimeout(() => { status.hidden = true; }, 4000);
    };

    try {
      const romPath = el('dw-rom-path')?.value.trim();
      const packageId = el('dw-pkg-id')?.value.trim();
      const packageName = el('dw-pkg-name')?.value.trim();
      const cpuVariant = el('dw-pkg-cpu')?.value || '8049';
      const clockHz = parseInt(el('dw-pkg-clock')?.value || '6000000', 10) || 6000000;
      const author = el('dw-pkg-author')?.value.trim() || 'BDMCS48SE User';

      if (!romPath) throw new Error(t('drawer.errSelectRom'));
      if (!packageId) throw new Error(t('drawer.errPackageId'));
      if (!packageName) throw new Error(t('drawer.errPackageName'));

      const params = {
        romPath,
        packageId,
        packageName,
        packageVersion: '1.0.0',
        author,
        description: `Paquete compilado desde ${packageName}`,
        license: 'CC0-1.0',
        cpuVariant,
        clockHz,
        profile: 'generic-mcs48',
        bankCount: 1,
        bankSizeBytes: cpuVariant === '8048' ? 1024 : 2048,
        addressBits: cpuVariant === '8048' ? 11 : 12,
      };

      const res = await callNative('convertRomToPackage', JSON.stringify(params));
      if (typeof res === 'string' && res.length > 0 && res !== 'null') throw new Error(res);
      show(t('drawer.msgPackageSuccess'), false);
      await refresh?.();
    } catch (error) {
      show(String(error?.message || error), true);
    }
  });
}
