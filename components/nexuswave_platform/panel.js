// NEXUSWAVE-FIRMWARE - the web panel of a node. Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"use strict";
const NAMES = {"en": "English", "es": "Español", "de": "Deutsch", "fr": "Français", "it": "Italiano", "ja": "日本語", "zh": "中文", "pt": "Português"};
const TEXTS = {
  "en": {"title": "Node panel", "password": "Password", "sign_in": "Sign in", "sign_out": "Sign out", "no_password": "This node has no password yet. Set one on the serial port with: panel password <secret>", "wrong_password": "Wrong password", "locked": "Too many wrong passwords. Wait and try again", "status": "Status", "settings": "Settings", "pins": "Pin map", "restart": "Restart", "confirm_restart": "Restart the node now?", "save": "Save", "saved": "Saved", "failed": "Not done", "current_password": "Current password", "new_password": "New password", "change_password": "Change password", "weak_password": "Password not accepted: 10 characters or more, not easy to guess", "not_now": "The node cannot restart now", "not_accepted": "Value not accepted", "next_start": "A change is used from the next start", "unconfirmed": "No pin has been confirmed on a board", "signal": "Signal", "gpio": "GPIO", "used": "Used by the firmware", "yes": "yes", "no": "no", "node": "Node", "health": "Health", "version": "Version", "address": "Address", "orders": "Orders it takes", "not_tried": "This panel has not been tried on a board", "update": "Update", "image_file": "Image (-app.bin)", "signature_file": "Signature file (.sig.json)", "send": "Send", "update_done": "Accepted; the node restarts", "update_refused": "The update was refused", "updates_off": "Packages sent to the node are off (update_direct)", "busy": "Another update is running", "serial_only": "Changed on the serial port only"},
  "es": {"title": "Panel del nodo", "password": "Contraseña", "sign_in": "Entrar", "sign_out": "Salir", "no_password": "Este nodo aún no tiene contraseña. Ponla por el puerto serie con: panel password <secreto>", "wrong_password": "Contraseña incorrecta", "locked": "Demasiadas contraseñas incorrectas. Espera y vuelve a probar", "status": "Estado", "settings": "Ajustes", "pins": "Mapa de pines", "restart": "Reiniciar", "confirm_restart": "¿Reiniciar el nodo ahora?", "save": "Guardar", "saved": "Guardado", "failed": "No se ha hecho", "current_password": "Contraseña actual", "new_password": "Contraseña nueva", "change_password": "Cambiar contraseña", "weak_password": "Contraseña no aceptada: 10 caracteres o más y difícil de adivinar", "not_now": "El nodo no puede reiniciarse ahora", "not_accepted": "Valor no aceptado", "next_start": "Un cambio se usa a partir del próximo arranque", "unconfirmed": "Ningún pin está confirmado en una placa", "signal": "Señal", "gpio": "GPIO", "used": "Usado por el firmware", "yes": "sí", "no": "no", "node": "Nodo", "health": "Salud", "version": "Versión", "address": "Dirección", "orders": "Órdenes que admite", "not_tried": "Este panel no se ha probado en una placa", "update": "Actualización", "image_file": "Imagen (-app.bin)", "signature_file": "Fichero de firma (.sig.json)", "send": "Enviar", "update_done": "Aceptada; el nodo se reinicia", "update_refused": "La actualización se ha rechazado", "updates_off": "Los paquetes enviados al nodo están desactivados (update_direct)", "busy": "Hay otra actualización en marcha", "serial_only": "Solo se cambia por el puerto serie"},
  "de": {"title": "Knotenoberfläche", "password": "Passwort", "sign_in": "Anmelden", "sign_out": "Abmelden", "no_password": "Dieser Knoten hat noch kein Passwort. Legen Sie es über die serielle Schnittstelle fest: panel password <geheim>", "wrong_password": "Falsches Passwort", "locked": "Zu viele falsche Passwörter. Bitte warten und erneut versuchen", "status": "Zustand", "settings": "Einstellungen", "pins": "Pinbelegung", "restart": "Neu starten", "confirm_restart": "Den Knoten jetzt neu starten?", "save": "Speichern", "saved": "Gespeichert", "failed": "Nicht ausgeführt", "current_password": "Aktuelles Passwort", "new_password": "Neues Passwort", "change_password": "Passwort ändern", "weak_password": "Passwort abgelehnt: mindestens 10 Zeichen und schwer zu erraten", "not_now": "Der Knoten kann jetzt nicht neu starten", "not_accepted": "Wert abgelehnt", "next_start": "Eine Änderung gilt ab dem nächsten Start", "unconfirmed": "Kein Pin wurde auf einer Platine bestätigt", "signal": "Signal", "gpio": "GPIO", "used": "Von der Firmware benutzt", "yes": "ja", "no": "nein", "node": "Knoten", "health": "Gesundheit", "version": "Version", "address": "Adresse", "orders": "Angenommene Befehle", "not_tried": "Diese Oberfläche wurde auf keiner Platine erprobt", "update": "Aktualisierung", "image_file": "Abbild (-app.bin)", "signature_file": "Signaturdatei (.sig.json)", "send": "Senden", "update_done": "Angenommen; der Knoten startet neu", "update_refused": "Die Aktualisierung wurde abgelehnt", "updates_off": "An den Knoten gesendete Pakete sind aus (update_direct)", "busy": "Eine andere Aktualisierung läuft", "serial_only": "Nur über die serielle Schnittstelle änderbar"},
  "fr": {"title": "Panneau du nœud", "password": "Mot de passe", "sign_in": "Se connecter", "sign_out": "Se déconnecter", "no_password": "Ce nœud n'a pas encore de mot de passe. Définissez-le sur le port série : panel password <secret>", "wrong_password": "Mot de passe incorrect", "locked": "Trop de mots de passe incorrects. Attendez puis réessayez", "status": "État", "settings": "Réglages", "pins": "Plan des broches", "restart": "Redémarrer", "confirm_restart": "Redémarrer le nœud maintenant ?", "save": "Enregistrer", "saved": "Enregistré", "failed": "Non effectué", "current_password": "Mot de passe actuel", "new_password": "Nouveau mot de passe", "change_password": "Changer le mot de passe", "weak_password": "Mot de passe refusé : 10 caractères ou plus, difficile à deviner", "not_now": "Le nœud ne peut pas redémarrer maintenant", "not_accepted": "Valeur refusée", "next_start": "Un changement s'applique au prochain démarrage", "unconfirmed": "Aucune broche n'a été confirmée sur une carte", "signal": "Signal", "gpio": "GPIO", "used": "Utilisée par le micrologiciel", "yes": "oui", "no": "non", "node": "Nœud", "health": "Santé", "version": "Version", "address": "Adresse", "orders": "Ordres acceptés", "not_tried": "Ce panneau n'a pas été essayé sur une carte", "update": "Mise à jour", "image_file": "Image (-app.bin)", "signature_file": "Fichier de signature (.sig.json)", "send": "Envoyer", "update_done": "Acceptée ; le nœud redémarre", "update_refused": "La mise à jour a été refusée", "updates_off": "Les paquets envoyés au nœud sont désactivés (update_direct)", "busy": "Une autre mise à jour est en cours", "serial_only": "Modifiable uniquement par le port série"},
  "it": {"title": "Pannello del nodo", "password": "Password", "sign_in": "Accedi", "sign_out": "Esci", "no_password": "Questo nodo non ha ancora una password. Impostala dalla porta seriale con: panel password <segreto>", "wrong_password": "Password errata", "locked": "Troppe password errate. Attendi e riprova", "status": "Stato", "settings": "Impostazioni", "pins": "Mappa dei pin", "restart": "Riavvia", "confirm_restart": "Riavviare il nodo ora?", "save": "Salva", "saved": "Salvato", "failed": "Non eseguito", "current_password": "Password attuale", "new_password": "Nuova password", "change_password": "Cambia password", "weak_password": "Password non accettata: 10 caratteri o più, difficile da indovinare", "not_now": "Il nodo non può riavviarsi ora", "not_accepted": "Valore non accettato", "next_start": "Una modifica vale dal prossimo avvio", "unconfirmed": "Nessun pin è stato confermato su una scheda", "signal": "Segnale", "gpio": "GPIO", "used": "Usato dal firmware", "yes": "sì", "no": "no", "node": "Nodo", "health": "Salute", "version": "Versione", "address": "Indirizzo", "orders": "Ordini accettati", "not_tried": "Questo pannello non è stato provato su una scheda", "update": "Aggiornamento", "image_file": "Immagine (-app.bin)", "signature_file": "File di firma (.sig.json)", "send": "Invia", "update_done": "Accettato; il nodo si riavvia", "update_refused": "L'aggiornamento è stato rifiutato", "updates_off": "I pacchetti inviati al nodo sono disattivati (update_direct)", "busy": "È in corso un altro aggiornamento", "serial_only": "Si cambia solo dalla porta seriale"},
  "ja": {"title": "ノードパネル", "password": "パスワード", "sign_in": "サインイン", "sign_out": "サインアウト", "no_password": "このノードにはまだパスワードがありません。シリアルポートで設定してください: panel password <秘密>", "wrong_password": "パスワードが違います", "locked": "パスワードの誤りが多すぎます。しばらく待って再試行してください", "status": "状態", "settings": "設定", "pins": "ピン配置", "restart": "再起動", "confirm_restart": "今すぐノードを再起動しますか?", "save": "保存", "saved": "保存しました", "failed": "実行できませんでした", "current_password": "現在のパスワード", "new_password": "新しいパスワード", "change_password": "パスワードを変更", "weak_password": "パスワードは使えません: 10文字以上で推測されにくいもの", "not_now": "今はノードを再起動できません", "not_accepted": "値が受け付けられません", "next_start": "変更は次回の起動から有効です", "unconfirmed": "どのピンも基板上で確認されていません", "signal": "信号", "gpio": "GPIO", "used": "ファームウェアで使用", "yes": "はい", "no": "いいえ", "node": "ノード", "health": "健全性", "version": "バージョン", "address": "アドレス", "orders": "受け付ける命令", "not_tried": "このパネルは基板で試されていません", "update": "更新", "image_file": "イメージ (-app.bin)", "signature_file": "署名ファイル (.sig.json)", "send": "送信", "update_done": "受け付けました。ノードは再起動します", "update_refused": "更新は拒否されました", "updates_off": "ノードへのパッケージ送信は無効です (update_direct)", "busy": "別の更新が実行中です", "serial_only": "シリアルポートでのみ変更できます"},
  "zh": {"title": "节点面板", "password": "密码", "sign_in": "登录", "sign_out": "退出登录", "no_password": "此节点尚未设置密码。请在串口设置: panel password <密码>", "wrong_password": "密码错误", "locked": "密码错误次数过多，请稍后再试", "status": "状态", "settings": "设置", "pins": "引脚图", "restart": "重启", "confirm_restart": "现在重启节点吗？", "save": "保存", "saved": "已保存", "failed": "未执行", "current_password": "当前密码", "new_password": "新密码", "change_password": "修改密码", "weak_password": "密码不被接受：至少10个字符且不易猜测", "not_now": "节点现在无法重启", "not_accepted": "值不被接受", "next_start": "更改将在下次启动时生效", "unconfirmed": "尚无任何引脚在电路板上得到确认", "signal": "信号", "gpio": "GPIO", "used": "固件使用", "yes": "是", "no": "否", "node": "节点", "health": "健康状况", "version": "版本", "address": "地址", "orders": "可接受的指令", "not_tried": "此面板尚未在电路板上试过", "update": "更新", "image_file": "映像 (-app.bin)", "signature_file": "签名文件 (.sig.json)", "send": "发送", "update_done": "已接受，节点将重启", "update_refused": "更新被拒绝", "updates_off": "向节点发送安装包的功能已关闭 (update_direct)", "busy": "另一项更新正在进行", "serial_only": "只能通过串口修改"},
  "pt": {"title": "Painel do nó", "password": "Palavra-passe", "sign_in": "Entrar", "sign_out": "Sair", "no_password": "Este nó ainda não tem palavra-passe. Defina-a na porta série com: panel password <segredo>", "wrong_password": "Palavra-passe errada", "locked": "Demasiadas palavras-passe erradas. Aguarde e tente de novo", "status": "Estado", "settings": "Definições", "pins": "Mapa de pinos", "restart": "Reiniciar", "confirm_restart": "Reiniciar o nó agora?", "save": "Guardar", "saved": "Guardado", "failed": "Não foi feito", "current_password": "Palavra-passe atual", "new_password": "Nova palavra-passe", "change_password": "Alterar palavra-passe", "weak_password": "Palavra-passe não aceite: 10 caracteres ou mais, difícil de adivinhar", "not_now": "O nó não pode reiniciar agora", "not_accepted": "Valor não aceite", "next_start": "Uma alteração é usada a partir do próximo arranque", "unconfirmed": "Nenhum pino foi confirmado numa placa", "signal": "Sinal", "gpio": "GPIO", "used": "Usado pelo firmware", "yes": "sim", "no": "não", "node": "Nó", "health": "Saúde", "version": "Versão", "address": "Endereço", "orders": "Ordens aceites", "not_tried": "Este painel não foi experimentado numa placa", "update": "Atualização", "image_file": "Imagem (-app.bin)", "signature_file": "Ficheiro de assinatura (.sig.json)", "send": "Enviar", "update_done": "Aceite; o nó vai reiniciar", "update_refused": "A atualização foi recusada", "updates_off": "Os pacotes enviados ao nó estão desligados (update_direct)", "busy": "Há outra atualização em curso", "serial_only": "Só se altera pela porta série"}
};
let lang = localStorage.getItem("lang") || (navigator.language || "en").slice(0, 2);
if (!TEXTS[lang]) lang = "en";
const t = (key) => TEXTS[lang][key];
const app = document.getElementById("app");
const message = document.getElementById("message");

function make(tag, text, parent) {
  const node = document.createElement(tag);
  if (text !== undefined && text !== null) node.textContent = text;
  if (parent) parent.appendChild(node);
  return node;
}
function say(key) { message.textContent = key ? t(key) : ""; }

async function api(path, body) {
  const options = { credentials: "same-origin" };
  if (body !== undefined) {
    options.method = "POST";
    options.headers = { "Content-Type": "application/json" };
    options.body = JSON.stringify(body);
  }
  const answer = await fetch(path, options);
  return read(answer);
}

async function read(answer) {
  const data = await answer.json();
  if (!answer.ok) {
    const error = new Error(data.error);
    error.reason = data.reason;
    throw error;
  }
  return data;
}

// The image goes as the body; the signature file, on one line, in a header.
async function upload(image, signature) {
  return read(await fetch("/api/update", {
    method: "POST",
    credentials: "same-origin",
    headers: { "Content-Type": "application/octet-stream", "X-Update-Signature": JSON.stringify(JSON.parse(await signature.text())) },
    body: image,
  }));
}

function failure(error) {
  const known = ["wrong_password", "locked", "weak_password", "not_now", "not_accepted", "no_password", "update_refused", "busy", "serial_only"];
  say(known.includes(error.message) ? error.message : "failed");
  if (error.reason) message.textContent += " (" + error.reason + ")";
  if (error.message === "sign_in") show();
}

function field(parent, key, type) {
  const label = make("label", t(key) + " ", parent);
  const input = make("input", null, label);
  input.type = type;
  return input;
}
function button(parent, key, action) {
  const node = make("button", t(key), parent);
  node.type = "button";
  node.addEventListener("click", () => action().catch(failure));
  return node;
}
function section(key) {
  const node = make("section", null, app);
  make("h2", t(key), node);
  return node;
}
function row(table, cells) {
  const line = make("tr", null, table);
  cells.forEach((cell) => make("td", cell, line));
  return line;
}

function signIn() {
  const box = section("sign_in");
  const password = field(box, "password", "password");
  password.autocomplete = "current-password";
  const enter = async () => { say(""); await api("/api/login", { password: password.value }); await show(); };
  password.addEventListener("keydown", (event) => { if (event.key === "Enter") enter().catch(failure); });
  button(box, "sign_in", enter);
}

async function panel() {
  const [now, stored, map] = [await api("/api/status"), await api("/api/settings"), await api("/api/pins")];

  const status = section("status");
  const table = make("table", null, status);
  row(table, [t("node"), now.identity.node_id + " (" + now.identity.component + ")"]);
  row(table, [t("version"), now.identity.version + " " + now.identity.board]);
  row(table, [t("health"), [now.status.health].concat(now.health_messages).join(", ")]);
  row(table, [t("address"), now.address]);
  row(table, [t("orders"), ["identify", "restart"].concat(now.capabilities).join(", ")]);
  button(status, "restart", async () => { if (confirm(t("confirm_restart"))) await api("/api/restart", {}); });
  button(status, "sign_out", async () => { await api("/api/logout", {}); say(""); await show(); });

  const settings = section("settings");
  make("p", t("next_start"), settings).className = "note";
  const list = make("table", null, settings);
  Object.entries(stored.settings).forEach(([key, value]) => {
    const line = row(list, [key]);
    const input = make("input", null, make("td", null, line));
    input.value = value;
    input.setAttribute("aria-label", key);
    if (stored.serial_only.includes(key)) {
      input.readOnly = true;
      make("td", t("serial_only"), line).className = "note";
      return;
    }
    button(make("td", null, line), "save", async () => { say(""); await api("/api/settings", { key: key, value: input.value }); say("saved"); });
  });

  const update = section("update");
  if (now.status.direct_updates) {
    const image = field(update, "image_file", "file");
    const signature = field(update, "signature_file", "file");
    button(update, "send", async () => {
      say("");
      if (!image.files.length || !signature.files.length) return say("failed");
      await upload(image.files[0], signature.files[0]);
      say("update_done");
    });
  } else {
    make("p", t("updates_off"), update).className = "note";
  }

  const password = section("change_password");
  const current = field(password, "current_password", "password");
  const next = field(password, "new_password", "password");
  button(password, "change_password", async () => {
    say("");
    await api("/api/password", { current: current.value, new: next.value });
    current.value = next.value = "";
    say("saved");
  });

  const pins = section("pins");
  make("p", map.board + ". " + t("unconfirmed"), pins).className = "note";
  const wiring = make("table", null, pins);
  row(wiring, [t("signal"), t("gpio"), t("used")]);
  map.pins.forEach((pin) => row(wiring, [pin.group + " " + pin.signal, String(pin.gpio), t(pin.used_by_firmware ? "yes" : "no")]));
}

async function show() {
  app.replaceChildren();
  document.documentElement.lang = lang;
  document.title = "NEXUSWAVE - " + t("title");
  const session = await api("/api/session");
  if (!session.password_set) make("p", t("no_password"), section("title"));
  else if (!session.signed_in) signIn();
  else await panel();
  make("p", t("not_tried"), app).className = "note";
}

const picker = document.getElementById("lang");
Object.entries(NAMES).forEach(([code, name]) => { make("option", name, picker).value = code; });
picker.value = lang;
picker.addEventListener("change", () => {
  lang = picker.value;
  localStorage.setItem("lang", lang);
  say("");
  show().catch(failure);
});
show().catch(failure);
