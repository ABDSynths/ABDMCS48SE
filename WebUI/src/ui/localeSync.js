/**
 * @file localeSync.js
 * @brief Sincronización de idioma y setup de UI compartida.
 * Strictly < 200 lines.
 */

export function createLocaleSync({ setLocale, applyI18n, navBar, buildNavMenus, t, hud, renderer, firmwareDrawer, engineState, getLocale, onLocaleChange }) {
  function setLocaleAll(locale) {
    setLocale(locale);
    applyI18n();
    navBar.setLocale?.(locale);
    navBar.setMenus?.(buildNavMenus(t));
    hud.sync();
    renderer.invalidate();
    firmwareDrawer.setLocale();
    if (engineState.get()) renderer.renderState(engineState.get());
  }

  onLocaleChange(() => setLocaleAll(getLocale()));

  return { setLocaleAll };
}
