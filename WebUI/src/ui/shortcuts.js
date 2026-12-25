/**
 * ABDMCS48SE -- ui/shortcuts.js
 * Global shortcuts: Undo, Redo, keyboard toggle, save, panic and settings.
 */

export function installShortcuts(actions = {}, win = typeof window !== 'undefined' ? window : null) {
  if (!win) return () => {};

  const handler = (event) => {
    const tag = document.activeElement ? document.activeElement.tagName.toLowerCase() : '';
    const isInput = tag === 'input' || tag === 'textarea' || tag === 'select';
    const mod = event.ctrlKey || event.metaKey;
    const key = String(event.key || '').toLowerCase();

    if (mod && key === ',' && !isInput) {
      event.preventDefault();
      actions.openSettings?.();
      return;
    }
    if (mod && key === 'z' && !event.shiftKey) {
      if (isInput) return;
      event.preventDefault();
      actions.undo?.();
      return;
    }
    if (mod && (key === 'y' || (event.shiftKey && key === 'z'))) {
      if (isInput) return;
      event.preventDefault();
      actions.redo?.();
      return;
    }
    if (mod && key === 'k') {
      if (isInput) return;
      event.preventDefault();
      actions.toggleKeyboard?.();
      return;
    }
    if (mod && key === 's') {
      event.preventDefault();
      actions.savePreset?.();
      return;
    }
    if (mod && key === 'q') {
      event.preventDefault();
      actions.panic?.();
    }
  };

  win.addEventListener('keydown', handler);
  return () => win.removeEventListener('keydown', handler);
}
