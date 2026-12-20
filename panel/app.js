// NEXUSWAVE-NODE-IP-MPX - panel script.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
const select = document.getElementById("language");
function apply(language) {
  document.documentElement.lang = language;
  for (const element of document.querySelectorAll("[data-text]")) {
    element.textContent = TEXTS[language][element.dataset.text];
  }
}
for (const language of Object.keys(TEXTS)) {
  select.add(new Option(language, language));
}
select.addEventListener("change", () => apply(select.value));
apply("en");
