/**
 * ABDMCS48SE -- ui/navBarConfig.js
 * SynthNavBar menus (SYNTH_NAVBAR.md section 11) plus the right HUD.
 */

import { THEME_FAMILIES } from '@abdsynths/shared/components';

export function buildNavMenus(t) {
  return [
    {
      name: t('navbar.menuFile'),
      nameEs: t('navbar.menuFile'),
      items: [
        {
          label: t('navbar.import'),
          labelEs: t('navbar.import'),
          submenu: [
            { label: t('navbar.importSmart'), labelEs: t('navbar.importSmart'), action: 'importSmart' },
            { separator: true },
            { label: t('navbar.importSysEx'), labelEs: t('navbar.importSysEx'), action: 'importSysEx' },
            { label: t('navbar.importRom'), labelEs: t('navbar.importRom'), action: 'importRom' },
            { label: t('navbar.importHex'), labelEs: t('navbar.importHex'), action: 'importHex' },
          ],
        },
        {
          label: t('navbar.export'),
          labelEs: t('navbar.export'),
          submenu: [
            { label: t('navbar.exportSysEx'), labelEs: t('navbar.exportSysEx'), action: 'exportSysEx' },
          ],
        },
        { separator: true },
        { label: t('navbar.savePreset'), labelEs: t('navbar.savePreset'), action: 'savePreset', shortcut: 'Ctrl+S' },
        { label: t('navbar.loadPreset'), labelEs: t('navbar.loadPreset'), action: 'loadPreset', shortcut: 'Ctrl+O' },
        { separator: true },
        { label: t('navbar.resetMachine'), labelEs: t('navbar.resetMachine'), action: 'resetMachine' },
        { label: 'Unified Bank Manager...', labelEs: 'Gestor de Bancos (Workspace)...', action: 'openUnifiedBankManager' },
        { label: t('navbar.panic'), labelEs: t('navbar.panic'), action: 'panic', shortcut: 'Ctrl+Q' },
      ],
    },
    {
      name: t('navbar.menuEdit'),
      nameEs: t('navbar.menuEdit'),
      items: [
        { label: t('navbar.undo'), labelEs: t('navbar.undo'), action: 'undo', shortcut: 'Ctrl+Z' },
        { label: t('navbar.redo'), labelEs: t('navbar.redo'), action: 'redo', shortcut: 'Ctrl+Y' },
        { label: t('navbar.compare'), labelEs: t('navbar.compare'), action: 'compare' },
        { separator: true },
        { label: t('navbar.randomizeMatrix'), labelEs: t('navbar.randomizeMatrix'), action: 'randomizeMatrix' },
        { label: t('navbar.resetMatrix'), labelEs: t('navbar.resetMatrix'), action: 'resetMatrix' },
        { separator: true },
        { label: t('navbar.midiLearn'), labelEs: t('navbar.midiLearn'), action: 'openMidiLearn' },
        { separator: true },
        { label: t('navbar.firmwareManager'), labelEs: t('navbar.firmwareManager'), action: 'openFirmwareDrawer' },
        { label: t('navbar.reloadFirmwares'), labelEs: t('navbar.reloadFirmwares'), action: 'refreshFirmwares' },
        { separator: true },
        { label: t('navbar.workspaceSettings'), labelEs: t('navbar.workspaceSettings'), action: 'openWorkspaceSettings' },
        { label: t('navbar.audioSettings'), labelEs: t('navbar.audioSettings'), action: 'openSettings', shortcut: 'Ctrl+,' },
      ],
    },
    {
      name: t('navbar.menuView'),
      nameEs: t('navbar.menuView'),
      items: [
        { label: t('navbar.toggleKeyboard'), labelEs: t('navbar.toggleKeyboard'), action: 'toggleKeyboard', shortcut: 'Ctrl+K' },
        { separator: true },
        {
          label: t('navbar.themeMenu'),
          labelEs: t('navbar.themeMenu'),
          submenu: THEME_FAMILIES.map((family) => ({
            label: family.label,
            labelEs: family.label,
            action: 'setThemeFamily',
            value: family.family,
          })),
        },
        {
          label: t('navbar.colorMode'),
          labelEs: t('navbar.colorMode'),
          submenu: [
            { label: t('navbar.modeDark'), labelEs: t('navbar.modeDark'), action: 'setColorMode', value: 'dark' },
            { label: t('navbar.modeLight'), labelEs: t('navbar.modeLight'), action: 'setColorMode', value: 'light' },
          ],
        },
        { label: t('navbar.toggleTheme'), labelEs: t('navbar.toggleTheme'), action: 'toggleMode' },
        { separator: true },
        {
          label: t('navbar.language'),
          labelEs: t('navbar.language'),
          submenu: [
            { label: t('navbar.langEn'), labelEs: t('navbar.langEn'), action: 'setLocale', value: 'en' },
            { label: t('navbar.langEs'), labelEs: t('navbar.langEs'), action: 'setLocale', value: 'es' },
          ],
        },
      ],
    },
    {
      name: t('navbar.menuHelp'),
      nameEs: t('navbar.menuHelp'),
      items: [
        { label: 'Check for Updates...', labelEs: 'Buscar Actualizaciones...', action: 'checkForUpdates' },
        { separator: true },
        { label: t('navbar.about'), labelEs: t('navbar.about'), action: 'about' },
      ],
    },
  ];
}

export function createNavHud({ t, onOpenFirmware, onOpenMidiLearn, onToggleTheme, onToggleLocale, getScheme, getLocale }) {
  const el = document.createElement('div');
  el.className = 'navbar-engine-status';

  const led = document.createElement('span');
  led.className = 'engine-badge-led';

  const pill = document.createElement('button');
  pill.type = 'button';
  pill.id = 'firmwareStatusPill';
  pill.className = 'navbar-pill';
  pill.textContent = 'MCS-48';
  pill.title = t('navbar.firmwareManager');
  pill.dataset.navPriority = '1';
  pill.addEventListener('click', () => onOpenFirmware?.());

  const learnBtn = document.createElement('button');
  learnBtn.type = 'button';
  learnBtn.className = 'abd-engine-btn';
  learnBtn.dataset.navPriority = '3';
  learnBtn.textContent = 'MIDI';
  learnBtn.title = t('navbar.midiLearn');
  learnBtn.addEventListener('click', () => onOpenMidiLearn?.());

  const themeBtn = document.createElement('button');
  themeBtn.type = 'button';
  themeBtn.className = 'abd-engine-btn';
  themeBtn.dataset.navPriority = '4';
  themeBtn.addEventListener('click', () => onToggleTheme?.());

  const localeBtn = document.createElement('button');
  localeBtn.type = 'button';
  localeBtn.className = 'abd-engine-btn';
  localeBtn.dataset.navPriority = '5';
  localeBtn.addEventListener('click', () => onToggleLocale?.());

  const sync = () => {
    themeBtn.textContent = getScheme?.() === 'dark' ? t('navbar.modeLight') : t('navbar.modeDark');
    themeBtn.title = t('navbar.toggleTheme');
    localeBtn.textContent = String(getLocale?.() || 'en').toUpperCase();
    localeBtn.title = t('navbar.language');
    pill.title = t('navbar.firmwareManager');
  };
  sync();

  el.append(led, pill, learnBtn, themeBtn, localeBtn);
  return { el, pill, sync };
}
