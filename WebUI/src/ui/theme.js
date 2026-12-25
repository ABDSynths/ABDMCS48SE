/**
 * ABDMCS48SE -- ui/theme.js
 * Shared ThemeManager: 11 THEME_FAMILIES plus a light/dark toggle.
 */

import { createThemeManager, THEME_FAMILIES, getThemeFamily } from '@abdsynths/shared/components';

export function createThemeController(options = {}) {
  const manager = createThemeManager({
    defaultFamily: options.defaultFamily || 'audiolab',
    familyStorageKey: 'abdsynths.themeFamily',
    schemeStorageKey: 'abdsynths.colorMode',
  });

  let family = manager.getFamily();
  let storedScheme = null;
  try {
    storedScheme = typeof localStorage !== 'undefined' ? localStorage.getItem('abdsynths.colorMode') : null;
  } catch { storedScheme = null; }
  let scheme = options.scheme === 'light' || options.scheme === 'dark'
    ? options.scheme
    : (storedScheme === 'light' ? 'light' : 'dark');

  const apply = (nextFamily = family, nextScheme = scheme) => {
    if (nextFamily) manager.setFamily(nextFamily);
    if (nextScheme === 'light' || nextScheme === 'dark') {
      manager.setScheme(nextScheme);
      scheme = nextScheme;
    }
    family = manager.getFamily();
    const themeId = manager.apply(scheme);
    if (typeof document !== 'undefined' && document.body) {
      document.body.setAttribute('data-theme', themeId);
    }
    options.onChange?.({ family, scheme, themeId });
    return themeId;
  };

  return {
    manager,
    families: THEME_FAMILIES,
    apply,
    getFamily: () => family,
    getScheme: () => scheme,
    getFamilyMeta: () => getThemeFamily(family) || THEME_FAMILIES[0],
    setFamily: (next) => apply(next, scheme),
    setScheme: (next) => apply(family, next),
    toggleScheme: () => apply(family, scheme === 'dark' ? 'light' : 'dark'),
    destroy: () => manager.destroy(),
  };
}
