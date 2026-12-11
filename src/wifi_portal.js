document.addEventListener('DOMContentLoaded', () => {
  const languageKey = 'lighthouse-bridge.language';
  let saved;
  try {
    saved = localStorage.getItem(languageKey);
  } catch (_) {}
  const initial = saved === 'de' || saved === 'en'
    ? saved
    : navigator.language.startsWith('de') ? 'de' : 'en';
  const picker = document.getElementById('portal-language');
  if (!picker) {
    const texts = document.querySelectorAll('[data-portal-de]');
    if (initial === 'de' && texts.length) {
      document.documentElement.lang = 'de';
      for (const node of texts) node.textContent = node.dataset.portalDe;
    }
    return;
  }

  const texts = document.querySelectorAll('[data-copy]');
  const copy = {
    en: { language: 'Language' },
    de: {
      title: 'Wie möchtest du verbinden?',
      intro: 'Verbinde die Bridge mit deinem Heim-WLAN oder nutze sie direkt ohne Router.',
      ssid: 'Setup-WLAN',
      home: 'Heim-WLAN',
      homeHelp: 'Für Alexa, Matter und dein Heimnetz.',
      localHelp: 'Direkt mit der Bridge verbinden, ohne Router.',
      info: 'Geräteinfo',
      exit: 'Setup verlassen',
      note: 'Deine Stationszuordnungen und bestehenden Matter-Kopplungen bleiben gespeichert.',
      language: 'Sprache',
    },
  };
  for (const node of texts) copy.en[node.dataset.copy] = node.textContent;

  function applyLanguage(lang) {
    document.documentElement.lang = lang;
    picker.value = lang;
    picker.setAttribute('aria-label', copy[lang].language);
    for (const node of texts) node.textContent = copy[lang][node.dataset.copy];
    document.title = 'Lighthouse Bridge · ' + (lang === 'de' ? 'WLAN-Setup' : 'Wi-Fi setup');
  }

  applyLanguage(initial);
  picker.addEventListener('change', () => {
    const lang = picker.value === 'de' ? 'de' : 'en';
    applyLanguage(lang);
    try {
      localStorage.setItem(languageKey, lang);
    } catch (_) {}
  });
});
