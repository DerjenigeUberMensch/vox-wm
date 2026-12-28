import { defineConfig } from 'vitepress'
import sidebar from './sidebar.json'

export default defineConfig({
    title: 'C Reference',
    appearance: 'dark',
    themeConfig: {
        nav: [{ text: 'Reference', link: '/' }],
        sidebar,
        search: { provider: 'local' },
        outline: [2, 3]
    }
})
