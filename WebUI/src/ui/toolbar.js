/**
 * ABDMCS48SE -- ui/toolbar.js
 * Wires the preset toolbar, firmware badge and quick actions.
 */

export function wireToolbar({ actions, onOpenFirmware } = {}) {
  const on = (id, event, handler) => {
    const el = document.getElementById(id);
    if (el) el.addEventListener(event, handler);
  };

  on('preset-save', 'click', () => actions.savePreset());
  on('preset-load', 'click', () => actions.loadPreset());
  on('preset-list', 'change', () => {
    const select = document.getElementById('preset-list');
    const input = document.getElementById('preset-name');
    if (select?.value && input) input.value = select.value;
  });
  on('toolbarFwBadge', 'click', () => onOpenFirmware?.());
  on('toolbarPanicBtn', 'click', () => actions.panic());
  on('toolbarResetCpuBtn', 'click', () => actions.resetMachine());
  on('openFirmwareDrawerBtn', 'click', () => onOpenFirmware?.());
}
