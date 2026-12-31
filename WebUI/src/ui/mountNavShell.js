import { createSynthNavBar } from '@abdsynths/shared/components';
import { installShortcuts } from './shortcuts.js';
import { buildNavMenus, createNavHud } from './navBarConfig.js';
import { createNavActions } from './navActions.js';
import { wireToolbar } from './toolbar.js';
import { createLocaleSync } from './localeSync.js';

export function mountNavShell(opts) {
  const {
    callNative, store, history, notices, t, theme, keyboard, fileIntake,
    settings, midiLearn, firmwareDrawer, panelApi, renderer, engineState,
    refresh, getLocale, setLocale, applyI18n, onLocaleChange,
  } = opts;
  let setLocaleAll = () => {};

  const hud = createNavHud({
    t,
    onOpenFirmware: () => firmwareDrawer.open(),
    onOpenMidiLearn: () => midiLearn.open(),
    onToggleTheme: () => theme.toggleScheme(),
    onToggleLocale: () => setLocaleAll(getLocale() === 'es' ? 'en' : 'es'),
    getScheme: () => theme.getScheme(),
    getLocale,
  });

  const { actions } = createNavActions({
    callNative,
    store,
    history,
    notices,
    t,
    theme,
    keyboard,
    fileIntake,
    settings,
    midiLearn,
    firmwareDrawer,
    panelApi,
    refresh,
    getLocale,
    setLocaleAll: (locale) => setLocaleAll(locale),
  });

  const navBar = createSynthNavBar({
    container: document.getElementById('navBarContainer'),
    brand: { title: 'BDMCS48SE', subtitle: 'MCS-48 Instrument' },
    locale: getLocale(),
    menus: buildNavMenus(t),
    rightSlot: hud.el,
    enableGlobalShortcuts: true,
    aboutDialog: {
      appName: t('navbar.aboutTitle'),
      version: '0.2.0',
      buildNumber: 'calibrated-release',
      description: t('navbar.aboutDescription'),
      repo: 'ABDSynths/ABDMCS48SE',
    },
    activeValues: (action) => {
      if (action === 'setLocale') return getLocale();
      if (action === 'setThemeFamily') return theme.getFamily();
      if (action === 'setColorMode') return theme.getScheme();
      return undefined;
    },
    actions,
  });

  wireToolbar({ actions, onOpenFirmware: () => firmwareDrawer.open() });

  ({ setLocaleAll } = createLocaleSync({
    setLocale, applyI18n, navBar, buildNavMenus, t, hud, renderer,
    firmwareDrawer, engineState, getLocale, onLocaleChange,
  }));

  installShortcuts({
    undo: actions.undo,
    redo: actions.redo,
    toggleKeyboard: actions.toggleKeyboard,
    savePreset: actions.savePreset,
    panic: actions.panic,
    openSettings: actions.openSettings,
  });

  return { hud, navBar, setLocaleAll };
}
