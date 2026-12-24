// NEXUSWAVE-FIRMWARE - the web panel of a node. Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"use strict";
const NAMES = {"en": "English", "es": "Español", "de": "Deutsch", "fr": "Français", "it": "Italiano", "ja": "日本語", "zh": "中文", "pt": "Português"};
const TEXTS = {
  "en": {"title": "Node panel", "password": "Password", "sign_in": "Sign in", "sign_out": "Sign out", "no_password": "This node has no password yet. Set one on the serial port with: panel password <secret>", "wrong_password": "Wrong password", "locked": "Too many wrong passwords. Wait and try again", "status": "Status", "settings": "Settings", "pins": "Pin map", "restart": "Restart", "confirm_restart": "Restart the node now?", "save": "Save", "saved": "Saved", "failed": "Not done", "current_password": "Current password", "new_password": "New password", "change_password": "Change password", "weak_password": "Password not accepted: 10 characters or more, not easy to guess", "not_now": "The node cannot restart now", "not_accepted": "Value not accepted", "next_start": "A change is used from the next start", "unconfirmed": "No pin has been confirmed on a board", "signal": "Signal", "gpio": "GPIO", "used": "Used by the firmware", "yes": "yes", "no": "no", "node": "Node", "health": "Health", "version": "Version", "address": "Address", "orders": "Orders it takes", "not_tried": "This panel has not been tried on a board", "update": "Update", "image_file": "Image (-app.bin)", "signature_file": "Signature file (.sig.json)", "send": "Send", "update_done": "Accepted; the node restarts", "update_refused": "The update was refused", "updates_off": "Packages sent to the node are off (update_direct)", "busy": "Another update is running", "serial_only": "Changed on the serial port only", "readings": "Readings", "simulated": "SIMULATED readings: made-up values, nothing is measured", "no_readings": "This node has no readings now. See the documentation for the serial command: sim", "s_ok": "OK", "s_warn": "Warning", "s_alarm": "Alarm", "s_unknown": "Unknown", "n_forward_power_w": "Forward power", "n_reflected_power_w": "Reflected power", "n_swr": "SWR", "n_pa_temperature_c": "Power stage temperature", "n_exhaust_temperature_c": "Exhaust air temperature", "n_supply_voltage_v": "Supply voltage", "n_drain_current_a": "Drain current", "n_consumption_w": "Consumption", "n_level_dbfs": "Audio level", "n_deviation_khz": "Peak deviation", "n_pilot_percent": "Pilot injection", "n_rds_percent": "RDS injection", "n_silence": "Silence", "n_active_source": "Source in use", "n_level_primary_dbfs": "Level, primary source", "n_level_backup_dbfs": "Level, backup source", "n_switches": "Source changes", "n_rds_settings": "RDS settings", "n_pi": "PI code", "n_ps": "Station name (PS)", "n_radiotext": "RadioText", "n_pty": "Programme type (PTY)", "n_ptyn": "Programme type name", "n_tp": "Traffic programme (TP)", "n_ta": "Traffic announcement (TA)", "n_stereo": "Stereo", "v_primary": "Primary", "v_backup": "Backup", "v_yes": "Yes", "v_no": "No", "v_in_use": "In use", "v_none": "None", "v_silent": "Silent", "v_audio": "Audio"},
  "es": {"title": "Panel del nodo", "password": "Contraseña", "sign_in": "Entrar", "sign_out": "Salir", "no_password": "Este nodo aún no tiene contraseña. Ponla por el puerto serie con: panel password <secreto>", "wrong_password": "Contraseña incorrecta", "locked": "Demasiadas contraseñas incorrectas. Espera y vuelve a probar", "status": "Estado", "settings": "Ajustes", "pins": "Mapa de pines", "restart": "Reiniciar", "confirm_restart": "¿Reiniciar el nodo ahora?", "save": "Guardar", "saved": "Guardado", "failed": "No se ha hecho", "current_password": "Contraseña actual", "new_password": "Contraseña nueva", "change_password": "Cambiar contraseña", "weak_password": "Contraseña no aceptada: 10 caracteres o más y difícil de adivinar", "not_now": "El nodo no puede reiniciarse ahora", "not_accepted": "Valor no aceptado", "next_start": "Un cambio se usa a partir del próximo arranque", "unconfirmed": "Ningún pin está confirmado en una placa", "signal": "Señal", "gpio": "GPIO", "used": "Usado por el firmware", "yes": "sí", "no": "no", "node": "Nodo", "health": "Salud", "version": "Versión", "address": "Dirección", "orders": "Órdenes que admite", "not_tried": "Este panel no se ha probado en una placa", "update": "Actualización", "image_file": "Imagen (-app.bin)", "signature_file": "Fichero de firma (.sig.json)", "send": "Enviar", "update_done": "Aceptada; el nodo se reinicia", "update_refused": "La actualización se ha rechazado", "updates_off": "Los paquetes enviados al nodo están desactivados (update_direct)", "busy": "Hay otra actualización en marcha", "serial_only": "Solo se cambia por el puerto serie", "readings": "Lecturas", "simulated": "Lecturas SIMULADAS: valores inventados, no se mide nada", "no_readings": "Este nodo no tiene lecturas ahora. Consulta en la documentación la orden serie: sim", "s_ok": "Correcto", "s_warn": "Aviso", "s_alarm": "Alarma", "s_unknown": "Desconocido", "n_forward_power_w": "Potencia directa", "n_reflected_power_w": "Potencia reflejada", "n_swr": "ROE", "n_pa_temperature_c": "Temperatura de la etapa de potencia", "n_exhaust_temperature_c": "Temperatura del aire de salida", "n_supply_voltage_v": "Tensión de alimentación", "n_drain_current_a": "Corriente de drenador", "n_consumption_w": "Consumo", "n_level_dbfs": "Nivel de audio", "n_deviation_khz": "Desviación de pico", "n_pilot_percent": "Inyección de piloto", "n_rds_percent": "Inyección de RDS", "n_silence": "Silencio", "n_active_source": "Fuente en uso", "n_level_primary_dbfs": "Nivel, fuente principal", "n_level_backup_dbfs": "Nivel, fuente de reserva", "n_switches": "Cambios de fuente", "n_rds_settings": "Ajustes RDS", "n_pi": "Código PI", "n_ps": "Nombre de emisora (PS)", "n_radiotext": "RadioText", "n_pty": "Tipo de programa (PTY)", "n_ptyn": "Nombre del tipo de programa", "n_tp": "Programa de tráfico (TP)", "n_ta": "Aviso de tráfico (TA)", "n_stereo": "Estéreo", "v_primary": "Principal", "v_backup": "Reserva", "v_yes": "Sí", "v_no": "No", "v_in_use": "En uso", "v_none": "Ninguno", "v_silent": "En silencio", "v_audio": "Con audio"},
  "de": {"title": "Knotenoberfläche", "password": "Passwort", "sign_in": "Anmelden", "sign_out": "Abmelden", "no_password": "Dieser Knoten hat noch kein Passwort. Legen Sie es über die serielle Schnittstelle fest: panel password <geheim>", "wrong_password": "Falsches Passwort", "locked": "Zu viele falsche Passwörter. Bitte warten und erneut versuchen", "status": "Zustand", "settings": "Einstellungen", "pins": "Pinbelegung", "restart": "Neu starten", "confirm_restart": "Den Knoten jetzt neu starten?", "save": "Speichern", "saved": "Gespeichert", "failed": "Nicht ausgeführt", "current_password": "Aktuelles Passwort", "new_password": "Neues Passwort", "change_password": "Passwort ändern", "weak_password": "Passwort abgelehnt: mindestens 10 Zeichen und schwer zu erraten", "not_now": "Der Knoten kann jetzt nicht neu starten", "not_accepted": "Wert abgelehnt", "next_start": "Eine Änderung gilt ab dem nächsten Start", "unconfirmed": "Kein Pin wurde auf einer Platine bestätigt", "signal": "Signal", "gpio": "GPIO", "used": "Von der Firmware benutzt", "yes": "ja", "no": "nein", "node": "Knoten", "health": "Gesundheit", "version": "Version", "address": "Adresse", "orders": "Angenommene Befehle", "not_tried": "Diese Oberfläche wurde auf keiner Platine erprobt", "update": "Aktualisierung", "image_file": "Abbild (-app.bin)", "signature_file": "Signaturdatei (.sig.json)", "send": "Senden", "update_done": "Angenommen; der Knoten startet neu", "update_refused": "Die Aktualisierung wurde abgelehnt", "updates_off": "An den Knoten gesendete Pakete sind aus (update_direct)", "busy": "Eine andere Aktualisierung läuft", "serial_only": "Nur über die serielle Schnittstelle änderbar", "readings": "Messwerte", "simulated": "SIMULIERTE Werte: erfunden, es wird nichts gemessen", "no_readings": "Dieser Knoten hat jetzt keine Messwerte. Siehe Dokumentation zum seriellen Befehl: sim", "s_ok": "In Ordnung", "s_warn": "Warnung", "s_alarm": "Alarm", "s_unknown": "Unbekannt", "n_forward_power_w": "Vorlaufleistung", "n_reflected_power_w": "Rücklaufleistung", "n_swr": "SWR", "n_pa_temperature_c": "Temperatur der Endstufe", "n_exhaust_temperature_c": "Ablufttemperatur", "n_supply_voltage_v": "Versorgungsspannung", "n_drain_current_a": "Drainstrom", "n_consumption_w": "Leistungsaufnahme", "n_level_dbfs": "Audiopegel", "n_deviation_khz": "Spitzenhub", "n_pilot_percent": "Pilotton-Anteil", "n_rds_percent": "RDS-Anteil", "n_silence": "Stille", "n_active_source": "Aktive Quelle", "n_level_primary_dbfs": "Pegel, Hauptquelle", "n_level_backup_dbfs": "Pegel, Reservequelle", "n_switches": "Quellenwechsel", "n_rds_settings": "RDS-Einstellungen", "n_pi": "PI-Code", "n_ps": "Sendername (PS)", "n_radiotext": "RadioText", "n_pty": "Programmart (PTY)", "n_ptyn": "Name der Programmart", "n_tp": "Verkehrsfunksender (TP)", "n_ta": "Verkehrsdurchsage (TA)", "n_stereo": "Stereo", "v_primary": "Haupt", "v_backup": "Reserve", "v_yes": "Ja", "v_no": "Nein", "v_in_use": "In Gebrauch", "v_none": "Keine", "v_silent": "Still", "v_audio": "Ton"},
  "fr": {"title": "Panneau du nœud", "password": "Mot de passe", "sign_in": "Se connecter", "sign_out": "Se déconnecter", "no_password": "Ce nœud n'a pas encore de mot de passe. Définissez-le sur le port série : panel password <secret>", "wrong_password": "Mot de passe incorrect", "locked": "Trop de mots de passe incorrects. Attendez puis réessayez", "status": "État", "settings": "Réglages", "pins": "Plan des broches", "restart": "Redémarrer", "confirm_restart": "Redémarrer le nœud maintenant ?", "save": "Enregistrer", "saved": "Enregistré", "failed": "Non effectué", "current_password": "Mot de passe actuel", "new_password": "Nouveau mot de passe", "change_password": "Changer le mot de passe", "weak_password": "Mot de passe refusé : 10 caractères ou plus, difficile à deviner", "not_now": "Le nœud ne peut pas redémarrer maintenant", "not_accepted": "Valeur refusée", "next_start": "Un changement s'applique au prochain démarrage", "unconfirmed": "Aucune broche n'a été confirmée sur une carte", "signal": "Signal", "gpio": "GPIO", "used": "Utilisée par le micrologiciel", "yes": "oui", "no": "non", "node": "Nœud", "health": "Santé", "version": "Version", "address": "Adresse", "orders": "Ordres acceptés", "not_tried": "Ce panneau n'a pas été essayé sur une carte", "update": "Mise à jour", "image_file": "Image (-app.bin)", "signature_file": "Fichier de signature (.sig.json)", "send": "Envoyer", "update_done": "Acceptée ; le nœud redémarre", "update_refused": "La mise à jour a été refusée", "updates_off": "Les paquets envoyés au nœud sont désactivés (update_direct)", "busy": "Une autre mise à jour est en cours", "serial_only": "Modifiable uniquement par le port série", "readings": "Mesures", "simulated": "Mesures SIMULÉES : valeurs inventées, rien n'est mesuré", "no_readings": "Ce nœud n'a pas de mesures pour l'instant. Voir la documentation pour la commande série : sim", "s_ok": "Correct", "s_warn": "Avertissement", "s_alarm": "Alarme", "s_unknown": "Inconnu", "n_forward_power_w": "Puissance directe", "n_reflected_power_w": "Puissance réfléchie", "n_swr": "ROS", "n_pa_temperature_c": "Température de l'étage de puissance", "n_exhaust_temperature_c": "Température de l'air extrait", "n_supply_voltage_v": "Tension d'alimentation", "n_drain_current_a": "Courant de drain", "n_consumption_w": "Consommation", "n_level_dbfs": "Niveau audio", "n_deviation_khz": "Excursion crête", "n_pilot_percent": "Injection du pilote", "n_rds_percent": "Injection RDS", "n_silence": "Silence", "n_active_source": "Source utilisée", "n_level_primary_dbfs": "Niveau, source principale", "n_level_backup_dbfs": "Niveau, source de secours", "n_switches": "Changements de source", "n_rds_settings": "Réglages RDS", "n_pi": "Code PI", "n_ps": "Nom de la station (PS)", "n_radiotext": "RadioText", "n_pty": "Type de programme (PTY)", "n_ptyn": "Nom du type de programme", "n_tp": "Info trafic (TP)", "n_ta": "Annonce trafic (TA)", "n_stereo": "Stéréo", "v_primary": "Principale", "v_backup": "Secours", "v_yes": "Oui", "v_no": "Non", "v_in_use": "En service", "v_none": "Aucun", "v_silent": "Silencieuse", "v_audio": "Audio"},
  "it": {"title": "Pannello del nodo", "password": "Password", "sign_in": "Accedi", "sign_out": "Esci", "no_password": "Questo nodo non ha ancora una password. Impostala dalla porta seriale con: panel password <segreto>", "wrong_password": "Password errata", "locked": "Troppe password errate. Attendi e riprova", "status": "Stato", "settings": "Impostazioni", "pins": "Mappa dei pin", "restart": "Riavvia", "confirm_restart": "Riavviare il nodo ora?", "save": "Salva", "saved": "Salvato", "failed": "Non eseguito", "current_password": "Password attuale", "new_password": "Nuova password", "change_password": "Cambia password", "weak_password": "Password non accettata: 10 caratteri o più, difficile da indovinare", "not_now": "Il nodo non può riavviarsi ora", "not_accepted": "Valore non accettato", "next_start": "Una modifica vale dal prossimo avvio", "unconfirmed": "Nessun pin è stato confermato su una scheda", "signal": "Segnale", "gpio": "GPIO", "used": "Usato dal firmware", "yes": "sì", "no": "no", "node": "Nodo", "health": "Salute", "version": "Versione", "address": "Indirizzo", "orders": "Ordini accettati", "not_tried": "Questo pannello non è stato provato su una scheda", "update": "Aggiornamento", "image_file": "Immagine (-app.bin)", "signature_file": "File di firma (.sig.json)", "send": "Invia", "update_done": "Accettato; il nodo si riavvia", "update_refused": "L'aggiornamento è stato rifiutato", "updates_off": "I pacchetti inviati al nodo sono disattivati (update_direct)", "busy": "È in corso un altro aggiornamento", "serial_only": "Si cambia solo dalla porta seriale", "readings": "Letture", "simulated": "Letture SIMULATE: valori inventati, non si misura nulla", "no_readings": "Questo nodo non ha letture ora. Vedi nella documentazione il comando seriale: sim", "s_ok": "Corretto", "s_warn": "Avviso", "s_alarm": "Allarme", "s_unknown": "Sconosciuto", "n_forward_power_w": "Potenza diretta", "n_reflected_power_w": "Potenza riflessa", "n_swr": "ROS", "n_pa_temperature_c": "Temperatura dello stadio di potenza", "n_exhaust_temperature_c": "Temperatura dell'aria in uscita", "n_supply_voltage_v": "Tensione di alimentazione", "n_drain_current_a": "Corrente di drain", "n_consumption_w": "Consumo", "n_level_dbfs": "Livello audio", "n_deviation_khz": "Deviazione di picco", "n_pilot_percent": "Iniezione del pilota", "n_rds_percent": "Iniezione RDS", "n_silence": "Silenzio", "n_active_source": "Sorgente in uso", "n_level_primary_dbfs": "Livello, sorgente principale", "n_level_backup_dbfs": "Livello, sorgente di riserva", "n_switches": "Cambi di sorgente", "n_rds_settings": "Impostazioni RDS", "n_pi": "Codice PI", "n_ps": "Nome della stazione (PS)", "n_radiotext": "RadioText", "n_pty": "Tipo di programma (PTY)", "n_ptyn": "Nome del tipo di programma", "n_tp": "Programma sul traffico (TP)", "n_ta": "Annuncio sul traffico (TA)", "n_stereo": "Stereo", "v_primary": "Principale", "v_backup": "Riserva", "v_yes": "Sì", "v_no": "No", "v_in_use": "In uso", "v_none": "Nessuno", "v_silent": "Muta", "v_audio": "Audio"},
  "ja": {"title": "ノードパネル", "password": "パスワード", "sign_in": "サインイン", "sign_out": "サインアウト", "no_password": "このノードにはまだパスワードがありません。シリアルポートで設定してください: panel password <秘密>", "wrong_password": "パスワードが違います", "locked": "パスワードの誤りが多すぎます。しばらく待って再試行してください", "status": "状態", "settings": "設定", "pins": "ピン配置", "restart": "再起動", "confirm_restart": "今すぐノードを再起動しますか?", "save": "保存", "saved": "保存しました", "failed": "実行できませんでした", "current_password": "現在のパスワード", "new_password": "新しいパスワード", "change_password": "パスワードを変更", "weak_password": "パスワードは使えません: 10文字以上で推測されにくいもの", "not_now": "今はノードを再起動できません", "not_accepted": "値が受け付けられません", "next_start": "変更は次回の起動から有効です", "unconfirmed": "どのピンも基板上で確認されていません", "signal": "信号", "gpio": "GPIO", "used": "ファームウェアで使用", "yes": "はい", "no": "いいえ", "node": "ノード", "health": "健全性", "version": "バージョン", "address": "アドレス", "orders": "受け付ける命令", "not_tried": "このパネルは基板で試されていません", "update": "更新", "image_file": "イメージ (-app.bin)", "signature_file": "署名ファイル (.sig.json)", "send": "送信", "update_done": "受け付けました。ノードは再起動します", "update_refused": "更新は拒否されました", "updates_off": "ノードへのパッケージ送信は無効です (update_direct)", "busy": "別の更新が実行中です", "serial_only": "シリアルポートでのみ変更できます", "readings": "測定値", "simulated": "シミュレーション値: 架空の値であり、何も測定していません", "no_readings": "このノードには現在測定値がありません。シリアル命令 sim についてはドキュメントを参照してください", "s_ok": "正常", "s_warn": "注意", "s_alarm": "警報", "s_unknown": "不明", "n_forward_power_w": "進行波電力", "n_reflected_power_w": "反射波電力", "n_swr": "SWR", "n_pa_temperature_c": "電力段の温度", "n_exhaust_temperature_c": "排気温度", "n_supply_voltage_v": "電源電圧", "n_drain_current_a": "ドレイン電流", "n_consumption_w": "消費電力", "n_level_dbfs": "音声レベル", "n_deviation_khz": "ピーク偏移", "n_pilot_percent": "パイロット注入量", "n_rds_percent": "RDS注入量", "n_silence": "無音", "n_active_source": "使用中の音源", "n_level_primary_dbfs": "レベル (主系)", "n_level_backup_dbfs": "レベル (予備系)", "n_switches": "音源の切替回数", "n_rds_settings": "RDS設定", "n_pi": "PIコード", "n_ps": "局名 (PS)", "n_radiotext": "RadioText", "n_pty": "番組タイプ (PTY)", "n_ptyn": "番組タイプ名", "n_tp": "交通情報局 (TP)", "n_ta": "交通情報放送中 (TA)", "n_stereo": "ステレオ", "v_primary": "主系", "v_backup": "予備系", "v_yes": "はい", "v_no": "いいえ", "v_in_use": "使用中", "v_none": "なし", "v_silent": "無音", "v_audio": "音声あり"},
  "zh": {"title": "节点面板", "password": "密码", "sign_in": "登录", "sign_out": "退出登录", "no_password": "此节点尚未设置密码。请在串口设置: panel password <密码>", "wrong_password": "密码错误", "locked": "密码错误次数过多，请稍后再试", "status": "状态", "settings": "设置", "pins": "引脚图", "restart": "重启", "confirm_restart": "现在重启节点吗？", "save": "保存", "saved": "已保存", "failed": "未执行", "current_password": "当前密码", "new_password": "新密码", "change_password": "修改密码", "weak_password": "密码不被接受：至少10个字符且不易猜测", "not_now": "节点现在无法重启", "not_accepted": "值不被接受", "next_start": "更改将在下次启动时生效", "unconfirmed": "尚无任何引脚在电路板上得到确认", "signal": "信号", "gpio": "GPIO", "used": "固件使用", "yes": "是", "no": "否", "node": "节点", "health": "健康状况", "version": "版本", "address": "地址", "orders": "可接受的指令", "not_tried": "此面板尚未在电路板上试过", "update": "更新", "image_file": "映像 (-app.bin)", "signature_file": "签名文件 (.sig.json)", "send": "发送", "update_done": "已接受，节点将重启", "update_refused": "更新被拒绝", "updates_off": "向节点发送安装包的功能已关闭 (update_direct)", "busy": "另一项更新正在进行", "serial_only": "只能通过串口修改", "readings": "读数", "simulated": "模拟读数: 虚构数值，未进行任何测量", "no_readings": "此节点目前没有读数。串口指令 sim 请参阅文档", "s_ok": "正常", "s_warn": "警告", "s_alarm": "告警", "s_unknown": "未知", "n_forward_power_w": "正向功率", "n_reflected_power_w": "反射功率", "n_swr": "驻波比", "n_pa_temperature_c": "功放级温度", "n_exhaust_temperature_c": "排风温度", "n_supply_voltage_v": "供电电压", "n_drain_current_a": "漏极电流", "n_consumption_w": "功耗", "n_level_dbfs": "音频电平", "n_deviation_khz": "峰值频偏", "n_pilot_percent": "导频注入量", "n_rds_percent": "RDS注入量", "n_silence": "静音", "n_active_source": "当前信号源", "n_level_primary_dbfs": "电平 (主用)", "n_level_backup_dbfs": "电平 (备用)", "n_switches": "信号源切换次数", "n_rds_settings": "RDS设置", "n_pi": "PI码", "n_ps": "电台名称 (PS)", "n_radiotext": "RadioText", "n_pty": "节目类型 (PTY)", "n_ptyn": "节目类型名称", "n_tp": "交通节目 (TP)", "n_ta": "交通播报 (TA)", "n_stereo": "立体声", "v_primary": "主用", "v_backup": "备用", "v_yes": "是", "v_no": "否", "v_in_use": "使用中", "v_none": "无", "v_silent": "静音", "v_audio": "有音频"},
  "pt": {"title": "Painel do nó", "password": "Palavra-passe", "sign_in": "Entrar", "sign_out": "Sair", "no_password": "Este nó ainda não tem palavra-passe. Defina-a na porta série com: panel password <segredo>", "wrong_password": "Palavra-passe errada", "locked": "Demasiadas palavras-passe erradas. Aguarde e tente de novo", "status": "Estado", "settings": "Definições", "pins": "Mapa de pinos", "restart": "Reiniciar", "confirm_restart": "Reiniciar o nó agora?", "save": "Guardar", "saved": "Guardado", "failed": "Não foi feito", "current_password": "Palavra-passe atual", "new_password": "Nova palavra-passe", "change_password": "Alterar palavra-passe", "weak_password": "Palavra-passe não aceite: 10 caracteres ou mais, difícil de adivinhar", "not_now": "O nó não pode reiniciar agora", "not_accepted": "Valor não aceite", "next_start": "Uma alteração é usada a partir do próximo arranque", "unconfirmed": "Nenhum pino foi confirmado numa placa", "signal": "Sinal", "gpio": "GPIO", "used": "Usado pelo firmware", "yes": "sim", "no": "não", "node": "Nó", "health": "Saúde", "version": "Versão", "address": "Endereço", "orders": "Ordens aceites", "not_tried": "Este painel não foi experimentado numa placa", "update": "Atualização", "image_file": "Imagem (-app.bin)", "signature_file": "Ficheiro de assinatura (.sig.json)", "send": "Enviar", "update_done": "Aceite; o nó vai reiniciar", "update_refused": "A atualização foi recusada", "updates_off": "Os pacotes enviados ao nó estão desligados (update_direct)", "busy": "Há outra atualização em curso", "serial_only": "Só se altera pela porta série", "readings": "Leituras", "simulated": "Leituras SIMULADAS: valores inventados, nada é medido", "no_readings": "Este nó não tem leituras agora. Consulte na documentação o comando série: sim", "s_ok": "Correto", "s_warn": "Aviso", "s_alarm": "Alarme", "s_unknown": "Desconhecido", "n_forward_power_w": "Potência direta", "n_reflected_power_w": "Potência refletida", "n_swr": "ROE", "n_pa_temperature_c": "Temperatura do andar de potência", "n_exhaust_temperature_c": "Temperatura do ar de saída", "n_supply_voltage_v": "Tensão de alimentação", "n_drain_current_a": "Corrente de dreno", "n_consumption_w": "Consumo", "n_level_dbfs": "Nível de áudio", "n_deviation_khz": "Desvio de pico", "n_pilot_percent": "Injeção do piloto", "n_rds_percent": "Injeção de RDS", "n_silence": "Silêncio", "n_active_source": "Fonte em uso", "n_level_primary_dbfs": "Nível, fonte principal", "n_level_backup_dbfs": "Nível, fonte de reserva", "n_switches": "Mudanças de fonte", "n_rds_settings": "Definições RDS", "n_pi": "Código PI", "n_ps": "Nome da estação (PS)", "n_radiotext": "RadioText", "n_pty": "Tipo de programa (PTY)", "n_ptyn": "Nome do tipo de programa", "n_tp": "Programa de trânsito (TP)", "n_ta": "Aviso de trânsito (TA)", "n_stereo": "Estéreo", "v_primary": "Principal", "v_backup": "Reserva", "v_yes": "Sim", "v_no": "Não", "v_in_use": "Em uso", "v_none": "Nenhum", "v_silent": "Em silêncio", "v_audio": "Com áudio"}
};
let lang = localStorage.getItem("lang") || (navigator.language || "en").slice(0, 2);
if (!TEXTS[lang]) lang = "en";
const t = (key) => TEXTS[lang][key];
// The name of a reading or of a word it takes: what the node sends when the panel has no text for it.
const named = (prefix, code) => TEXTS[lang][prefix + code] || code;
const UNITS = { w: "W", c: "°C", v: "V", a: "A", khz: "kHz", dbfs: "dBFS", percent: "%" };
const REFRESH_MS = 3000;
let timer = 0;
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

function drawReadings(box, data) {
  box.replaceChildren();
  if (data.simulated) make("p", t("simulated"), box).className = "simulated";
  if (!data.available || !data.readings.length) {
    make("p", t("no_readings"), box).className = "note";
    return;
  }
  const grid = make("div", null, box);
  grid.className = "tiles";
  data.readings.forEach((reading) => {
    const tile = make("div", null, grid);
    tile.className = "tile " + reading.state;
    make("span", named("n_", reading.name), tile).className = "name";
    const unit = UNITS[reading.name.slice(reading.name.lastIndexOf("_") + 1)];
    const value = make("span", named("v_", reading.value), tile);
    value.className = "value";
    if (unit && reading.value !== "-") make("small", " " + unit, value);
    if (reading.state) make("span", named("s_", reading.state), tile).className = "state";
  });
}

async function refreshReadings(box) {
  try {
    drawReadings(box, await api("/api/readings"));
  } catch (error) {
    clearInterval(timer);
    if (error.message === "sign_in") await show();
  }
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

  const readings = section("readings");
  readings.className = "wide";
  const box = make("div", null, readings);
  await refreshReadings(box);
  clearInterval(timer);
  timer = setInterval(() => refreshReadings(box), REFRESH_MS);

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
  settings.className = "wide";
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
  clearInterval(timer);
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
