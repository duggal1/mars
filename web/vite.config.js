import {readFileSync} from 'node:fs'
import {posix} from 'node:path'
import {defineConfig} from 'vite'

// llms-full.txt is the README and the benchmark notes, so it can never disagree with them.
const repo = 'https://github.com/duggal1/mars/blob/main/'
const page = file => readFileSync(new URL('../' + file, import.meta.url), 'utf8')
  .replace(/\]\((?!https?:|#)([^)]+)\)/g, (_, path) => `](${repo}${posix.join(posix.dirname(file), path)})`)
  .replace(/<\/?(p|br|h1|img|details|summary|a)\b[^>]*>/g, '')
  .replace(/\n{3,}/g, '\n\n').trim()
const docs = {
  name: 'docs-for-agents',
  generateBundle() {
    this.emitFile({type: 'asset', fileName: 'llms-full.txt', source: page('README.md') + '\n\n---\n\n' + page('benchmarks/README.md') + '\n'})
  }
}
export default defineConfig({base: './', plugins: [docs]})
