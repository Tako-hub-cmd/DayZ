import { STRINGS } from './strings.js';

let language = 'en';
const missing = new Set();

export function setLanguage(index) {
    language = index === 1 ? 'en' : 'de';
    document.documentElement.lang = language;
}

export function t(id) {
    const text = STRINGS[language][id];
    if (text === undefined) {
        missing.add(id);
        return id;
    }
    return text;
}

export const missingStrings = () => [...missing];
export const currentLanguage = () => language;
