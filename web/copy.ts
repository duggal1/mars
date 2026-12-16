for (const button of document.querySelectorAll<HTMLButtonElement>('[data-copy]')) {
  const command = button.parentElement?.querySelector('code')
  let timer = 0
  button.addEventListener('click', async () => {
    try {
      await navigator.clipboard.writeText(command?.textContent ?? '')
      button.textContent = 'Copied'
    } catch {
      // Clipboard access can be blocked. Select the command so it can be copied by hand.
      if (command) getSelection()?.selectAllChildren(command)
      button.textContent = 'Press ⌘C'
    }
    clearTimeout(timer)
    timer = setTimeout(() => { button.textContent = 'Copy' }, 2000)
  })
}
export {}
