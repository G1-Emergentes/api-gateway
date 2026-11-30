const apiOrigin = window.location.origin;
document.getElementById('api-origin').textContent = apiOrigin;
document.getElementById('example-origin').textContent = apiOrigin;

const copyStatus = document.getElementById('copy-status');
for (const button of document.querySelectorAll('[data-copy]')) {
  const code = document.getElementById(button.dataset.copy);
  button.hidden = false;
  button.addEventListener('click', async () => {
    try {
      await navigator.clipboard.writeText(code.textContent);
      button.textContent = 'Copiado';
      copyStatus.textContent = 'Ejemplo copiado al portapapeles.';
      window.setTimeout(() => { button.textContent = 'Copiar'; }, 1800);
    } catch {
      const selection = window.getSelection();
      const range = document.createRange();
      range.selectNodeContents(code);
      selection.removeAllRanges();
      selection.addRange(range);
      copyStatus.textContent = 'Ejemplo seleccionado. Usa el comando de copiar de tu dispositivo.';
    }
  });
}
