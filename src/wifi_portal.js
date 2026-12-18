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
    const list = document.getElementById('networks');
    if (list) {
      const input = list.form.elements.s;
      const refresh = document.querySelector('a[href="/wifi"]');
      const status = document.getElementById('scan-status');
      const de = initial === 'de';
      if (de) list.setAttribute('aria-label', 'Verfügbare Netzwerke');
      list.hidden = false;
      function populate(source) {
        const names = new Set(Array.from(source.options, option => option.value));
        names.delete('');
        if (!names.size) return false;
        list.length = 1;
        for (const name of names) list.add(new Option(name, name));
        status.textContent = '';
        list.disabled = false;
        return true;
      }
      list.onchange = () => {
        if (list.value) input.value = list.value;
        list.selectedIndex = 0;
      };
      async function scan() {
        if (list.disabled) return;
        list.disabled = true;
        list.selectedIndex = 0;
        status.textContent = de ? 'Suche läuft …' : 'Scanning …';
        for (let attempt = 0; attempt < 3; attempt++) {
          await new Promise(resolve => setTimeout(resolve, 2200));
          const controller = new AbortController();
          const timer = setTimeout(() => controller.abort(), 6000);
          try {
            const response = await fetch('/wifi', {cache: 'no-store', signal: controller.signal});
            if (!response.ok) continue;
            const doc = new DOMParser().parseFromString(await response.text(), 'text/html');
            const result = doc.getElementById('networks');
            if (result && populate(result)) return;
          } catch (_) {
            // The setup AP may briefly leave its channel during a scan.
          } finally {
            clearTimeout(timer);
          }
        }
        status.textContent = de ? 'Keine neuen Ergebnisse' : 'No new results';
        list.disabled = false;
      }
      refresh.onclick = event => { event.preventDefault(); scan(); };
      if (!populate(list)) scan();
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
