// NEXUSWAVE-FIRMWARE - the web panel of a node. Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"use strict";
const NAMES = {"en": "English", "es": "Español", "de": "Deutsch", "fr": "Français", "it": "Italiano", "ja": "日本語", "zh": "中文", "pt": "Português"};
const TEXTS = {
  "en": {"show_secret": "Show", "hide_secret": "Hide", "title": "Node panel", "password": "Password", "sign_in": "Sign in", "sign_out": "Sign out", "no_password": "This node has no password yet. Set one on the serial port with: panel password <secret>", "wrong_password": "Wrong password", "locked": "Too many wrong passwords. Wait and try again", "status": "Status", "settings": "Settings", "pins": "Pin map", "restart": "Restart", "confirm_restart": "Restart the node now?", "save": "Save", "saved": "Saved", "failed": "Not done", "current_password": "Current password", "new_password": "New password", "change_password": "Change password", "weak_password": "Password not accepted: 10 characters or more, not easy to guess", "not_now": "The node cannot restart now", "not_accepted": "Value not accepted", "next_start": "A change is used from the next start", "unconfirmed": "No pin has been confirmed on a board", "signal": "Signal", "gpio": "GPIO", "used": "Used by the firmware", "yes": "yes", "no": "no", "node": "Node", "health": "Health", "version": "Version", "address": "Address", "orders": "Orders it takes", "not_tried": "This panel has not been tried on a board", "update": "Update", "image_file": "Image (-app.bin)", "signature_file": "Signature file (.sig.json)", "send": "Send", "update_done": "Accepted; the node restarts", "update_refused": "The update was refused", "updates_off": "Packages sent to the node are off (update_direct)", "busy": "Another update is running", "serial_only": "Changed on the serial port only", "readings": "Readings", "simulated": "SIMULATED readings: made-up values, nothing is measured", "no_readings": "This node has no readings now. See the documentation for the serial command: sim", "s_ok": "OK", "s_warn": "Warning", "s_alarm": "Alarm", "s_unknown": "Unknown", "n_forward_power_w": "Forward power", "n_reflected_power_w": "Reflected power", "n_swr": "SWR", "n_pa_temperature_c": "Power stage temperature", "n_exhaust_temperature_c": "Exhaust air temperature", "n_supply_voltage_v": "Supply voltage", "n_drain_current_a": "Drain current", "n_consumption_w": "Consumption", "n_level_dbfs": "Audio level", "n_deviation_khz": "Peak deviation", "n_pilot_percent": "Pilot injection", "n_rds_percent": "RDS injection", "n_silence": "Silence", "n_active_source": "Source in use", "n_level_primary_dbfs": "Level, primary source", "n_level_backup_dbfs": "Level, backup source", "n_switches": "Source changes", "n_rds_settings": "RDS settings", "n_pi": "PI code", "n_ps": "Station name (PS)", "n_radiotext": "RadioText", "n_pty": "Programme type (PTY)", "n_ptyn": "Programme type name", "n_tp": "Traffic programme (TP)", "n_ta": "Traffic announcement (TA)", "n_stereo": "Stereo", "v_primary": "Primary", "v_backup": "Backup", "v_yes": "Yes", "v_no": "No", "v_in_use": "In use", "v_none": "None", "v_silent": "Silent", "v_audio": "Audio", "simulation": "Simulation", "m_off": "Off", "m_normal": "Normal", "m_swr": "High SWR", "m_hot": "Too hot", "m_supply": "Supply too low", "m_tx_off": "Transmitter off", "m_silence": "Silence", "m_backup": "Backup source", "m_deviation": "Too much deviation", "m_pilot": "Pilot fault", "m_interlock": "Interlock open", "m_mute": "Muted", "n_frequency_mhz": "Frequency", "n_power_setpoint_w": "Power setpoint", "n_power_max_w": "Node maximum", "n_interlock": "Interlock", "n_muted": "Mute", "n_fault": "Fault", "n_ps_list": "Programme name list", "n_ps_frame": "Name in the list", "n_long_ps": "Long name", "v_open": "Open", "v_closed": "Closed", "g_node": "Node and network", "g_panel": "Panel and updates", "g_audio": "Audio on the network", "g_power": "Transmitter power", "g_other": "Other", "sw_on": "On", "sw_off": "Off", "sw_built": "As built", "functions": "Functions of this node", "functions_note": "Used at once. New settings from the server replace them.", "k_node_id": "Node name", "k_ip_address": "IP address (empty: DHCP)", "k_ip_netmask": "Netmask", "k_ip_gateway": "Gateway", "k_ip_dns": "DNS server", "k_ntp_server": "Time server", "k_mqtt_uri": "Broker address", "k_web_panel": "Web panel", "k_panel_sim": "Simulation from this panel", "k_update_direct": "Update by sending a package", "k_update_github": "Update from GitHub", "k_github_owner": "GitHub account of the releases", "k_audio_listen": "Receive audio", "k_audio_multicast": "Multicast", "k_audio_group": "Multicast group, path A", "k_audio_group_b": "Multicast group, path B", "k_audio_redundancy": "Second path (redundancy)", "k_audio_rtcp": "RTCP reports", "k_audio_ptp": "Follow a PTP clock", "k_audio_ptp_domain": "PTP domain", "k_audio_link_offset_ms": "Link offset (ms)", "k_audio_sap": "Take announced sessions (SAP)", "k_audio_sap_session": "Name of the announced session", "k_audio_jitter_stats": "Measure jitter", "k_power_control": "Take power orders", "k_max_power_w": "Maximum of this node (W)", "k_power_schedule": "Own power timetable", "k_power_slots": "Timetable (HH:MM=W, ...)", "k_power_utc_offset_min": "Minutes from UTC", "c_schedule": "RDS timetable", "c_now_playing": "\"Now playing\" input", "c_uecp": "UECP input", "c_tp": "Traffic programme (TP)", "c_ta": "Traffic announcement (TA)", "c_clock": "Clock time (CT)", "c_ps_mode": "Station name (PS) rotation", "c_ps": "Station name (PS)", "c_radiotext": "RadioText (RT)", "o_static": "Fixed", "o_scroll": "Scrolling", "o_frames": "List of names in turn", "n_scheduled_power_w": "Power of the timetable", "n_power_schedule": "Own power timetable", "v_following": "followed", "v_no_time": "no time of day", "v_waiting": "waiting", "confirm_alarm": "Put the emergency warning on air? Radios may interrupt what they are playing.", "c_tmc": "Traffic messages (TMC)", "c_ews": "Emergency warnings (EWS)", "c_ews_alarm": "Warning on air", "n_tmc": "Traffic messages (TMC)", "n_ews": "Emergency warnings (EWS)", "n_ews_alarm": "Warning on air", "o_off": "Off", "o_test": "Test", "o_alarm": "ALARM", "v_off": "off", "v_test": "test", "v_alarm": "ALARM", "k_power_fallback": "Server counts as gone when", "k_power_fallback_delay_s": "Delay before the node takes over (s)", "o_link": "the link with the broker is lost", "o_silent": "it sends no order", "n_power_authority": "Who decides the power", "v_server": "the server", "v_node": "this node (no server)", "v_server_waiting": "the server (not heard, waiting)", "v_standby": "in reserve"},
  "es": {"show_secret": "Mostrar", "hide_secret": "Ocultar", "title": "Panel del nodo", "password": "Contraseña", "sign_in": "Entrar", "sign_out": "Salir", "no_password": "Este nodo aún no tiene contraseña. Ponla por el puerto serie con: panel password <secreto>", "wrong_password": "Contraseña incorrecta", "locked": "Demasiadas contraseñas incorrectas. Espera y vuelve a probar", "status": "Estado", "settings": "Ajustes", "pins": "Mapa de pines", "restart": "Reiniciar", "confirm_restart": "¿Reiniciar el nodo ahora?", "save": "Guardar", "saved": "Guardado", "failed": "No se ha hecho", "current_password": "Contraseña actual", "new_password": "Contraseña nueva", "change_password": "Cambiar contraseña", "weak_password": "Contraseña no aceptada: 10 caracteres o más y difícil de adivinar", "not_now": "El nodo no puede reiniciarse ahora", "not_accepted": "Valor no aceptado", "next_start": "Un cambio se usa a partir del próximo arranque", "unconfirmed": "Ningún pin está confirmado en una placa", "signal": "Señal", "gpio": "GPIO", "used": "Usado por el firmware", "yes": "sí", "no": "no", "node": "Nodo", "health": "Salud", "version": "Versión", "address": "Dirección", "orders": "Órdenes que admite", "not_tried": "Este panel no se ha probado en una placa", "update": "Actualización", "image_file": "Imagen (-app.bin)", "signature_file": "Fichero de firma (.sig.json)", "send": "Enviar", "update_done": "Aceptada; el nodo se reinicia", "update_refused": "La actualización se ha rechazado", "updates_off": "Los paquetes enviados al nodo están desactivados (update_direct)", "busy": "Hay otra actualización en marcha", "serial_only": "Solo se cambia por el puerto serie", "readings": "Lecturas", "simulated": "Lecturas SIMULADAS: valores inventados, no se mide nada", "no_readings": "Este nodo no tiene lecturas ahora. Consulta en la documentación la orden serie: sim", "s_ok": "Correcto", "s_warn": "Aviso", "s_alarm": "Alarma", "s_unknown": "Desconocido", "n_forward_power_w": "Potencia directa", "n_reflected_power_w": "Potencia reflejada", "n_swr": "ROE", "n_pa_temperature_c": "Temperatura de la etapa de potencia", "n_exhaust_temperature_c": "Temperatura del aire de salida", "n_supply_voltage_v": "Tensión de alimentación", "n_drain_current_a": "Corriente de drenador", "n_consumption_w": "Consumo", "n_level_dbfs": "Nivel de audio", "n_deviation_khz": "Desviación de pico", "n_pilot_percent": "Inyección de piloto", "n_rds_percent": "Inyección de RDS", "n_silence": "Silencio", "n_active_source": "Fuente en uso", "n_level_primary_dbfs": "Nivel, fuente principal", "n_level_backup_dbfs": "Nivel, fuente de reserva", "n_switches": "Cambios de fuente", "n_rds_settings": "Ajustes RDS", "n_pi": "Código PI", "n_ps": "Nombre de emisora (PS)", "n_radiotext": "RadioText", "n_pty": "Tipo de programa (PTY)", "n_ptyn": "Nombre del tipo de programa", "n_tp": "Programa de tráfico (TP)", "n_ta": "Aviso de tráfico (TA)", "n_stereo": "Estéreo", "v_primary": "Principal", "v_backup": "Reserva", "v_yes": "Sí", "v_no": "No", "v_in_use": "En uso", "v_none": "Ninguno", "v_silent": "En silencio", "v_audio": "Con audio", "simulation": "Simulación", "m_off": "Apagada", "m_normal": "Normal", "m_swr": "ROE alta", "m_hot": "Demasiado caliente", "m_supply": "Alimentación baja", "m_tx_off": "Transmisor apagado", "m_silence": "Silencio", "m_backup": "Fuente de reserva", "m_deviation": "Desviación excesiva", "m_pilot": "Fallo del piloto", "m_interlock": "Enclavamiento abierto", "m_mute": "Silenciado", "n_frequency_mhz": "Frecuencia", "n_power_setpoint_w": "Consigna de potencia", "n_power_max_w": "Máximo del nodo", "n_interlock": "Enclavamiento", "n_muted": "Silenciado", "n_fault": "Fallo", "n_ps_list": "Lista de nombres de emisora", "n_ps_frame": "Nombre de la lista", "n_long_ps": "Nombre largo", "v_open": "Abierto", "v_closed": "Cerrado", "g_node": "Nodo y red", "g_panel": "Panel y actualizaciones", "g_audio": "Audio en red", "g_power": "Potencia del transmisor", "g_other": "Otros", "sw_on": "Encendido", "sw_off": "Apagado", "sw_built": "Como se compiló", "functions": "Funciones de este nodo", "functions_note": "Se usan al momento. Los ajustes nuevos del servidor los sustituyen.", "k_node_id": "Nombre del nodo", "k_ip_address": "Dirección IP (vacía: DHCP)", "k_ip_netmask": "Máscara de red", "k_ip_gateway": "Puerta de enlace", "k_ip_dns": "Servidor DNS", "k_ntp_server": "Servidor de hora", "k_mqtt_uri": "Dirección del broker", "k_web_panel": "Panel web", "k_panel_sim": "Simulación desde este panel", "k_update_direct": "Actualizar enviando un paquete", "k_update_github": "Actualizar desde GitHub", "k_github_owner": "Cuenta de GitHub de las versiones", "k_audio_listen": "Recibir audio", "k_audio_multicast": "Multicast", "k_audio_group": "Grupo multicast, camino A", "k_audio_group_b": "Grupo multicast, camino B", "k_audio_redundancy": "Segundo camino (redundancia)", "k_audio_rtcp": "Informes RTCP", "k_audio_ptp": "Seguir un reloj PTP", "k_audio_ptp_domain": "Dominio PTP", "k_audio_link_offset_ms": "Desfase de enlace (ms)", "k_audio_sap": "Tomar sesiones anunciadas (SAP)", "k_audio_sap_session": "Nombre de la sesión anunciada", "k_audio_jitter_stats": "Medir la fluctuación (jitter)", "k_power_control": "Aceptar órdenes de potencia", "k_max_power_w": "Máximo de este nodo (W)", "k_power_schedule": "Horario de potencia propio", "k_power_slots": "Franjas (HH:MM=W, ...)", "k_power_utc_offset_min": "Minutos respecto a UTC", "c_schedule": "Parrilla RDS", "c_now_playing": "Entrada \"ahora suena\"", "c_uecp": "Entrada UECP", "c_tp": "Programa de tráfico (TP)", "c_ta": "Aviso de tráfico (TA)", "c_clock": "Hora (CT)", "c_ps_mode": "Rotación del nombre (PS)", "c_ps": "Nombre de la emisora (PS)", "c_radiotext": "RadioText (RT)", "o_static": "Fijo", "o_scroll": "Deslizante", "o_frames": "Lista de nombres por turnos", "n_scheduled_power_w": "Potencia del horario", "n_power_schedule": "Horario de potencia propio", "v_following": "seguido", "v_no_time": "sin hora", "v_waiting": "en espera", "confirm_alarm": "¿Poner en antena el aviso de emergencia? Las radios pueden interrumpir lo que suena.", "c_tmc": "Mensajes de tráfico (TMC)", "c_ews": "Avisos de emergencia (EWS)", "c_ews_alarm": "Aviso en antena", "n_tmc": "Mensajes de tráfico (TMC)", "n_ews": "Avisos de emergencia (EWS)", "n_ews_alarm": "Aviso en antena", "o_off": "Apagado", "o_test": "Prueba", "o_alarm": "ALARMA", "v_off": "apagado", "v_test": "prueba", "v_alarm": "ALARMA", "k_power_fallback": "El servidor se da por ausente cuando", "k_power_fallback_delay_s": "Plazo antes de que mande el nodo (s)", "o_link": "se pierde el enlace con el broker", "o_silent": "no envía ninguna orden", "n_power_authority": "Quién manda en la potencia", "v_server": "el servidor", "v_node": "este nodo (sin servidor)", "v_server_waiting": "el servidor (sin noticias, esperando)", "v_standby": "de reserva"},
  "de": {"show_secret": "Anzeigen", "hide_secret": "Verbergen", "title": "Knotenoberfläche", "password": "Passwort", "sign_in": "Anmelden", "sign_out": "Abmelden", "no_password": "Dieser Knoten hat noch kein Passwort. Legen Sie es über die serielle Schnittstelle fest: panel password <geheim>", "wrong_password": "Falsches Passwort", "locked": "Zu viele falsche Passwörter. Bitte warten und erneut versuchen", "status": "Zustand", "settings": "Einstellungen", "pins": "Pinbelegung", "restart": "Neu starten", "confirm_restart": "Den Knoten jetzt neu starten?", "save": "Speichern", "saved": "Gespeichert", "failed": "Nicht ausgeführt", "current_password": "Aktuelles Passwort", "new_password": "Neues Passwort", "change_password": "Passwort ändern", "weak_password": "Passwort abgelehnt: mindestens 10 Zeichen und schwer zu erraten", "not_now": "Der Knoten kann jetzt nicht neu starten", "not_accepted": "Wert abgelehnt", "next_start": "Eine Änderung gilt ab dem nächsten Start", "unconfirmed": "Kein Pin wurde auf einer Platine bestätigt", "signal": "Signal", "gpio": "GPIO", "used": "Von der Firmware benutzt", "yes": "ja", "no": "nein", "node": "Knoten", "health": "Gesundheit", "version": "Version", "address": "Adresse", "orders": "Angenommene Befehle", "not_tried": "Diese Oberfläche wurde auf keiner Platine erprobt", "update": "Aktualisierung", "image_file": "Abbild (-app.bin)", "signature_file": "Signaturdatei (.sig.json)", "send": "Senden", "update_done": "Angenommen; der Knoten startet neu", "update_refused": "Die Aktualisierung wurde abgelehnt", "updates_off": "An den Knoten gesendete Pakete sind aus (update_direct)", "busy": "Eine andere Aktualisierung läuft", "serial_only": "Nur über die serielle Schnittstelle änderbar", "readings": "Messwerte", "simulated": "SIMULIERTE Werte: erfunden, es wird nichts gemessen", "no_readings": "Dieser Knoten hat jetzt keine Messwerte. Siehe Dokumentation zum seriellen Befehl: sim", "s_ok": "In Ordnung", "s_warn": "Warnung", "s_alarm": "Alarm", "s_unknown": "Unbekannt", "n_forward_power_w": "Vorlaufleistung", "n_reflected_power_w": "Rücklaufleistung", "n_swr": "SWR", "n_pa_temperature_c": "Temperatur der Endstufe", "n_exhaust_temperature_c": "Ablufttemperatur", "n_supply_voltage_v": "Versorgungsspannung", "n_drain_current_a": "Drainstrom", "n_consumption_w": "Leistungsaufnahme", "n_level_dbfs": "Audiopegel", "n_deviation_khz": "Spitzenhub", "n_pilot_percent": "Pilotton-Anteil", "n_rds_percent": "RDS-Anteil", "n_silence": "Stille", "n_active_source": "Aktive Quelle", "n_level_primary_dbfs": "Pegel, Hauptquelle", "n_level_backup_dbfs": "Pegel, Reservequelle", "n_switches": "Quellenwechsel", "n_rds_settings": "RDS-Einstellungen", "n_pi": "PI-Code", "n_ps": "Sendername (PS)", "n_radiotext": "RadioText", "n_pty": "Programmart (PTY)", "n_ptyn": "Name der Programmart", "n_tp": "Verkehrsfunksender (TP)", "n_ta": "Verkehrsdurchsage (TA)", "n_stereo": "Stereo", "v_primary": "Haupt", "v_backup": "Reserve", "v_yes": "Ja", "v_no": "Nein", "v_in_use": "In Gebrauch", "v_none": "Keine", "v_silent": "Still", "v_audio": "Ton", "simulation": "Simulation", "m_off": "Aus", "m_normal": "Normal", "m_swr": "Hohes SWR", "m_hot": "Zu heiß", "m_supply": "Versorgung zu niedrig", "m_tx_off": "Sender aus", "m_silence": "Stille", "m_backup": "Reservequelle", "m_deviation": "Zu viel Hub", "m_pilot": "Pilottonfehler", "m_interlock": "Verriegelung offen", "m_mute": "Stummgeschaltet", "n_frequency_mhz": "Frequenz", "n_power_setpoint_w": "Leistungssollwert", "n_power_max_w": "Maximum des Knotens", "n_interlock": "Verriegelung", "n_muted": "Stumm", "n_fault": "Störung", "n_ps_list": "Liste der Sendernamen", "n_ps_frame": "Name der Liste", "n_long_ps": "Langer Name", "v_open": "Offen", "v_closed": "Geschlossen", "g_node": "Knoten und Netzwerk", "g_panel": "Oberfläche und Updates", "g_audio": "Audio im Netzwerk", "g_power": "Senderleistung", "g_other": "Sonstiges", "sw_on": "Ein", "sw_off": "Aus", "sw_built": "Wie im Abbild", "functions": "Funktionen dieses Knotens", "functions_note": "Sofort wirksam. Neue Einstellungen vom Server ersetzen sie.", "k_node_id": "Knotenname", "k_ip_address": "IP-Adresse (leer: DHCP)", "k_ip_netmask": "Netzmaske", "k_ip_gateway": "Gateway", "k_ip_dns": "DNS-Server", "k_ntp_server": "Zeitserver", "k_mqtt_uri": "Broker-Adresse", "k_web_panel": "Weboberfläche", "k_panel_sim": "Simulation über diese Oberfläche", "k_update_direct": "Update durch Senden eines Pakets", "k_update_github": "Update von GitHub", "k_github_owner": "GitHub-Konto der Releases", "k_audio_listen": "Audio empfangen", "k_audio_multicast": "Multicast", "k_audio_group": "Multicast-Gruppe, Weg A", "k_audio_group_b": "Multicast-Gruppe, Weg B", "k_audio_redundancy": "Zweiter Weg (Redundanz)", "k_audio_rtcp": "RTCP-Berichte", "k_audio_ptp": "Einer PTP-Uhr folgen", "k_audio_ptp_domain": "PTP-Domäne", "k_audio_link_offset_ms": "Link-Offset (ms)", "k_audio_sap": "Angekündigte Sitzungen nutzen (SAP)", "k_audio_sap_session": "Name der angekündigten Sitzung", "k_audio_jitter_stats": "Jitter messen", "k_power_control": "Leistungsbefehle annehmen", "k_max_power_w": "Maximum dieses Knotens (W)", "k_power_schedule": "Eigener Leistungsplan", "k_power_slots": "Plan (HH:MM=W, ...)", "k_power_utc_offset_min": "Minuten zu UTC", "c_schedule": "RDS-Zeitplan", "c_now_playing": "Eingang „Läuft gerade“", "c_uecp": "UECP-Eingang", "c_tp": "Verkehrsprogramm (TP)", "c_ta": "Verkehrsdurchsage (TA)", "c_clock": "Uhrzeit (CT)", "c_ps_mode": "Wechsel des Sendernamens (PS)", "c_ps": "Sendername (PS)", "c_radiotext": "RadioText (RT)", "o_static": "Fest", "o_scroll": "Lauftext", "o_frames": "Namensliste im Wechsel", "n_scheduled_power_w": "Leistung laut Plan", "n_power_schedule": "Eigener Leistungsplan", "v_following": "wird befolgt", "v_no_time": "keine Uhrzeit", "v_waiting": "wartet", "confirm_alarm": "Katastrophenwarnung auf Sendung nehmen? Radios können ihre Wiedergabe unterbrechen.", "c_tmc": "Verkehrsmeldungen (TMC)", "c_ews": "Katastrophenwarnungen (EWS)", "c_ews_alarm": "Warnung auf Sendung", "n_tmc": "Verkehrsmeldungen (TMC)", "n_ews": "Katastrophenwarnungen (EWS)", "n_ews_alarm": "Warnung auf Sendung", "o_off": "Aus", "o_test": "Test", "o_alarm": "ALARM", "v_off": "aus", "v_test": "Test", "v_alarm": "ALARM", "k_power_fallback": "Server gilt als abwesend, wenn", "k_power_fallback_delay_s": "Wartezeit, bis der Knoten übernimmt (s)", "o_link": "die Verbindung zum Broker fehlt", "o_silent": "er keinen Befehl sendet", "n_power_authority": "Wer die Leistung bestimmt", "v_server": "der Server", "v_node": "dieser Knoten (kein Server)", "v_server_waiting": "der Server (nicht gehört, Wartezeit)", "v_standby": "in Reserve"},
  "fr": {"show_secret": "Afficher", "hide_secret": "Masquer", "title": "Panneau du nœud", "password": "Mot de passe", "sign_in": "Se connecter", "sign_out": "Se déconnecter", "no_password": "Ce nœud n'a pas encore de mot de passe. Définissez-le sur le port série : panel password <secret>", "wrong_password": "Mot de passe incorrect", "locked": "Trop de mots de passe incorrects. Attendez puis réessayez", "status": "État", "settings": "Réglages", "pins": "Plan des broches", "restart": "Redémarrer", "confirm_restart": "Redémarrer le nœud maintenant ?", "save": "Enregistrer", "saved": "Enregistré", "failed": "Non effectué", "current_password": "Mot de passe actuel", "new_password": "Nouveau mot de passe", "change_password": "Changer le mot de passe", "weak_password": "Mot de passe refusé : 10 caractères ou plus, difficile à deviner", "not_now": "Le nœud ne peut pas redémarrer maintenant", "not_accepted": "Valeur refusée", "next_start": "Un changement s'applique au prochain démarrage", "unconfirmed": "Aucune broche n'a été confirmée sur une carte", "signal": "Signal", "gpio": "GPIO", "used": "Utilisée par le micrologiciel", "yes": "oui", "no": "non", "node": "Nœud", "health": "Santé", "version": "Version", "address": "Adresse", "orders": "Ordres acceptés", "not_tried": "Ce panneau n'a pas été essayé sur une carte", "update": "Mise à jour", "image_file": "Image (-app.bin)", "signature_file": "Fichier de signature (.sig.json)", "send": "Envoyer", "update_done": "Acceptée ; le nœud redémarre", "update_refused": "La mise à jour a été refusée", "updates_off": "Les paquets envoyés au nœud sont désactivés (update_direct)", "busy": "Une autre mise à jour est en cours", "serial_only": "Modifiable uniquement par le port série", "readings": "Mesures", "simulated": "Mesures SIMULÉES : valeurs inventées, rien n'est mesuré", "no_readings": "Ce nœud n'a pas de mesures pour l'instant. Voir la documentation pour la commande série : sim", "s_ok": "Correct", "s_warn": "Avertissement", "s_alarm": "Alarme", "s_unknown": "Inconnu", "n_forward_power_w": "Puissance directe", "n_reflected_power_w": "Puissance réfléchie", "n_swr": "ROS", "n_pa_temperature_c": "Température de l'étage de puissance", "n_exhaust_temperature_c": "Température de l'air extrait", "n_supply_voltage_v": "Tension d'alimentation", "n_drain_current_a": "Courant de drain", "n_consumption_w": "Consommation", "n_level_dbfs": "Niveau audio", "n_deviation_khz": "Excursion crête", "n_pilot_percent": "Injection du pilote", "n_rds_percent": "Injection RDS", "n_silence": "Silence", "n_active_source": "Source utilisée", "n_level_primary_dbfs": "Niveau, source principale", "n_level_backup_dbfs": "Niveau, source de secours", "n_switches": "Changements de source", "n_rds_settings": "Réglages RDS", "n_pi": "Code PI", "n_ps": "Nom de la station (PS)", "n_radiotext": "RadioText", "n_pty": "Type de programme (PTY)", "n_ptyn": "Nom du type de programme", "n_tp": "Info trafic (TP)", "n_ta": "Annonce trafic (TA)", "n_stereo": "Stéréo", "v_primary": "Principale", "v_backup": "Secours", "v_yes": "Oui", "v_no": "Non", "v_in_use": "En service", "v_none": "Aucun", "v_silent": "Silencieuse", "v_audio": "Audio", "simulation": "Simulation", "m_off": "Arrêtée", "m_normal": "Normal", "m_swr": "ROS élevé", "m_hot": "Trop chaud", "m_supply": "Alimentation trop basse", "m_tx_off": "Émetteur éteint", "m_silence": "Silence", "m_backup": "Source de secours", "m_deviation": "Excursion excessive", "m_pilot": "Défaut du pilote", "m_interlock": "Verrouillage ouvert", "m_mute": "Coupé", "n_frequency_mhz": "Fréquence", "n_power_setpoint_w": "Consigne de puissance", "n_power_max_w": "Maximum du nœud", "n_interlock": "Verrouillage", "n_muted": "Coupure du son", "n_fault": "Défaut", "n_ps_list": "Liste des noms de station", "n_ps_frame": "Nom de la liste", "n_long_ps": "Nom long", "v_open": "Ouvert", "v_closed": "Fermé", "g_node": "Nœud et réseau", "g_panel": "Panneau et mises à jour", "g_audio": "Audio sur le réseau", "g_power": "Puissance de l'émetteur", "g_other": "Autres", "sw_on": "Activé", "sw_off": "Désactivé", "sw_built": "Comme compilé", "functions": "Fonctions de ce nœud", "functions_note": "Appliqués tout de suite. Les nouveaux réglages du serveur les remplacent.", "k_node_id": "Nom du nœud", "k_ip_address": "Adresse IP (vide : DHCP)", "k_ip_netmask": "Masque de réseau", "k_ip_gateway": "Passerelle", "k_ip_dns": "Serveur DNS", "k_ntp_server": "Serveur de temps", "k_mqtt_uri": "Adresse du broker", "k_web_panel": "Panneau web", "k_panel_sim": "Simulation depuis ce panneau", "k_update_direct": "Mise à jour par envoi d'un paquet", "k_update_github": "Mise à jour depuis GitHub", "k_github_owner": "Compte GitHub des versions", "k_audio_listen": "Recevoir l'audio", "k_audio_multicast": "Multidiffusion", "k_audio_group": "Groupe multicast, chemin A", "k_audio_group_b": "Groupe multicast, chemin B", "k_audio_redundancy": "Second chemin (redondance)", "k_audio_rtcp": "Rapports RTCP", "k_audio_ptp": "Suivre une horloge PTP", "k_audio_ptp_domain": "Domaine PTP", "k_audio_link_offset_ms": "Décalage de liaison (ms)", "k_audio_sap": "Utiliser les sessions annoncées (SAP)", "k_audio_sap_session": "Nom de la session annoncée", "k_audio_jitter_stats": "Mesurer la gigue", "k_power_control": "Accepter les ordres de puissance", "k_max_power_w": "Maximum de ce nœud (W)", "k_power_schedule": "Grille de puissance propre", "k_power_slots": "Plages (HH:MM=W, ...)", "k_power_utc_offset_min": "Minutes par rapport à UTC", "c_schedule": "Grille RDS", "c_now_playing": "Entrée « en cours de diffusion »", "c_uecp": "Entrée UECP", "c_tp": "Programme d'info trafic (TP)", "c_ta": "Annonce trafic (TA)", "c_clock": "Heure (CT)", "c_ps_mode": "Rotation du nom (PS)", "c_ps": "Nom de la station (PS)", "c_radiotext": "RadioText (RT)", "o_static": "Fixe", "o_scroll": "Défilant", "o_frames": "Liste de noms à tour de rôle", "n_scheduled_power_w": "Puissance de la grille", "n_power_schedule": "Grille de puissance propre", "v_following": "suivie", "v_no_time": "sans heure", "v_waiting": "en attente", "confirm_alarm": "Mettre l'alerte d'urgence à l'antenne ? Les postes peuvent interrompre leur lecture.", "c_tmc": "Messages trafic (TMC)", "c_ews": "Alertes d'urgence (EWS)", "c_ews_alarm": "Alerte à l'antenne", "n_tmc": "Messages trafic (TMC)", "n_ews": "Alertes d'urgence (EWS)", "n_ews_alarm": "Alerte à l'antenne", "o_off": "Désactivé", "o_test": "Essai", "o_alarm": "ALARME", "v_off": "désactivé", "v_test": "essai", "v_alarm": "ALARME", "k_power_fallback": "Le serveur est considéré absent quand", "k_power_fallback_delay_s": "Délai avant que le nœud prenne la main (s)", "o_link": "la liaison avec le broker est perdue", "o_silent": "il n'envoie aucun ordre", "n_power_authority": "Qui décide de la puissance", "v_server": "le serveur", "v_node": "ce nœud (sans serveur)", "v_server_waiting": "le serveur (sans nouvelles, attente)", "v_standby": "en réserve"},
  "it": {"show_secret": "Mostra", "hide_secret": "Nascondi", "title": "Pannello del nodo", "password": "Password", "sign_in": "Accedi", "sign_out": "Esci", "no_password": "Questo nodo non ha ancora una password. Impostala dalla porta seriale con: panel password <segreto>", "wrong_password": "Password errata", "locked": "Troppe password errate. Attendi e riprova", "status": "Stato", "settings": "Impostazioni", "pins": "Mappa dei pin", "restart": "Riavvia", "confirm_restart": "Riavviare il nodo ora?", "save": "Salva", "saved": "Salvato", "failed": "Non eseguito", "current_password": "Password attuale", "new_password": "Nuova password", "change_password": "Cambia password", "weak_password": "Password non accettata: 10 caratteri o più, difficile da indovinare", "not_now": "Il nodo non può riavviarsi ora", "not_accepted": "Valore non accettato", "next_start": "Una modifica vale dal prossimo avvio", "unconfirmed": "Nessun pin è stato confermato su una scheda", "signal": "Segnale", "gpio": "GPIO", "used": "Usato dal firmware", "yes": "sì", "no": "no", "node": "Nodo", "health": "Salute", "version": "Versione", "address": "Indirizzo", "orders": "Ordini accettati", "not_tried": "Questo pannello non è stato provato su una scheda", "update": "Aggiornamento", "image_file": "Immagine (-app.bin)", "signature_file": "File di firma (.sig.json)", "send": "Invia", "update_done": "Accettato; il nodo si riavvia", "update_refused": "L'aggiornamento è stato rifiutato", "updates_off": "I pacchetti inviati al nodo sono disattivati (update_direct)", "busy": "È in corso un altro aggiornamento", "serial_only": "Si cambia solo dalla porta seriale", "readings": "Letture", "simulated": "Letture SIMULATE: valori inventati, non si misura nulla", "no_readings": "Questo nodo non ha letture ora. Vedi nella documentazione il comando seriale: sim", "s_ok": "Corretto", "s_warn": "Avviso", "s_alarm": "Allarme", "s_unknown": "Sconosciuto", "n_forward_power_w": "Potenza diretta", "n_reflected_power_w": "Potenza riflessa", "n_swr": "ROS", "n_pa_temperature_c": "Temperatura dello stadio di potenza", "n_exhaust_temperature_c": "Temperatura dell'aria in uscita", "n_supply_voltage_v": "Tensione di alimentazione", "n_drain_current_a": "Corrente di drain", "n_consumption_w": "Consumo", "n_level_dbfs": "Livello audio", "n_deviation_khz": "Deviazione di picco", "n_pilot_percent": "Iniezione del pilota", "n_rds_percent": "Iniezione RDS", "n_silence": "Silenzio", "n_active_source": "Sorgente in uso", "n_level_primary_dbfs": "Livello, sorgente principale", "n_level_backup_dbfs": "Livello, sorgente di riserva", "n_switches": "Cambi di sorgente", "n_rds_settings": "Impostazioni RDS", "n_pi": "Codice PI", "n_ps": "Nome della stazione (PS)", "n_radiotext": "RadioText", "n_pty": "Tipo di programma (PTY)", "n_ptyn": "Nome del tipo di programma", "n_tp": "Programma sul traffico (TP)", "n_ta": "Annuncio sul traffico (TA)", "n_stereo": "Stereo", "v_primary": "Principale", "v_backup": "Riserva", "v_yes": "Sì", "v_no": "No", "v_in_use": "In uso", "v_none": "Nessuno", "v_silent": "Muta", "v_audio": "Audio", "simulation": "Simulazione", "m_off": "Spenta", "m_normal": "Normale", "m_swr": "ROS alto", "m_hot": "Troppo caldo", "m_supply": "Alimentazione bassa", "m_tx_off": "Trasmettitore spento", "m_silence": "Silenzio", "m_backup": "Sorgente di riserva", "m_deviation": "Deviazione eccessiva", "m_pilot": "Guasto del pilota", "m_interlock": "Interblocco aperto", "m_mute": "Silenziato", "n_frequency_mhz": "Frequenza", "n_power_setpoint_w": "Potenza richiesta", "n_power_max_w": "Massimo del nodo", "n_interlock": "Interblocco", "n_muted": "Muto", "n_fault": "Guasto", "n_ps_list": "Elenco dei nomi della stazione", "n_ps_frame": "Nome dell'elenco", "n_long_ps": "Nome lungo", "v_open": "Aperto", "v_closed": "Chiuso", "g_node": "Nodo e rete", "g_panel": "Pannello e aggiornamenti", "g_audio": "Audio in rete", "g_power": "Potenza del trasmettitore", "g_other": "Altro", "sw_on": "Acceso", "sw_off": "Spento", "sw_built": "Come compilato", "functions": "Funzioni di questo nodo", "functions_note": "Usati subito. Le nuove impostazioni del server li sostituiscono.", "k_node_id": "Nome del nodo", "k_ip_address": "Indirizzo IP (vuoto: DHCP)", "k_ip_netmask": "Maschera di rete", "k_ip_gateway": "Gateway", "k_ip_dns": "Server DNS", "k_ntp_server": "Server dell'ora", "k_mqtt_uri": "Indirizzo del broker", "k_web_panel": "Pannello web", "k_panel_sim": "Simulazione da questo pannello", "k_update_direct": "Aggiornamento inviando un pacchetto", "k_update_github": "Aggiornamento da GitHub", "k_github_owner": "Account GitHub delle release", "k_audio_listen": "Ricevi audio", "k_audio_multicast": "Multicast", "k_audio_group": "Gruppo multicast, percorso A", "k_audio_group_b": "Gruppo multicast, percorso B", "k_audio_redundancy": "Secondo percorso (ridondanza)", "k_audio_rtcp": "Rapporti RTCP", "k_audio_ptp": "Segui un orologio PTP", "k_audio_ptp_domain": "Dominio PTP", "k_audio_link_offset_ms": "Offset di collegamento (ms)", "k_audio_sap": "Usa sessioni annunciate (SAP)", "k_audio_sap_session": "Nome della sessione annunciata", "k_audio_jitter_stats": "Misura il jitter", "k_power_control": "Accetta ordini di potenza", "k_max_power_w": "Massimo di questo nodo (W)", "k_power_schedule": "Orario di potenza proprio", "k_power_slots": "Fasce (HH:MM=W, ...)", "k_power_utc_offset_min": "Minuti rispetto a UTC", "c_schedule": "Palinsesto RDS", "c_now_playing": "Ingresso \"in onda ora\"", "c_uecp": "Ingresso UECP", "c_tp": "Programma sul traffico (TP)", "c_ta": "Annuncio sul traffico (TA)", "c_clock": "Ora (CT)", "c_ps_mode": "Rotazione del nome (PS)", "c_ps": "Nome dell'emittente (PS)", "c_radiotext": "RadioText (RT)", "o_static": "Fisso", "o_scroll": "Scorrevole", "o_frames": "Elenco di nomi a turno", "n_scheduled_power_w": "Potenza dell'orario", "n_power_schedule": "Orario di potenza proprio", "v_following": "seguito", "v_no_time": "senza ora", "v_waiting": "in attesa", "confirm_alarm": "Mandare in onda l'allarme di emergenza? Le radio possono interrompere l'ascolto.", "c_tmc": "Messaggi sul traffico (TMC)", "c_ews": "Allarmi di emergenza (EWS)", "c_ews_alarm": "Allarme in onda", "n_tmc": "Messaggi sul traffico (TMC)", "n_ews": "Allarmi di emergenza (EWS)", "n_ews_alarm": "Allarme in onda", "o_off": "Spento", "o_test": "Prova", "o_alarm": "ALLARME", "v_off": "spento", "v_test": "prova", "v_alarm": "ALLARME", "k_power_fallback": "Il server è considerato assente quando", "k_power_fallback_delay_s": "Attesa prima che comandi il nodo (s)", "o_link": "si perde il collegamento con il broker", "o_silent": "non invia alcun ordine", "n_power_authority": "Chi decide la potenza", "v_server": "il server", "v_node": "questo nodo (senza server)", "v_server_waiting": "il server (non si sente, attesa)", "v_standby": "di riserva"},
  "ja": {"show_secret": "表示", "hide_secret": "非表示", "title": "ノードパネル", "password": "パスワード", "sign_in": "サインイン", "sign_out": "サインアウト", "no_password": "このノードにはまだパスワードがありません。シリアルポートで設定してください: panel password <秘密>", "wrong_password": "パスワードが違います", "locked": "パスワードの誤りが多すぎます。しばらく待って再試行してください", "status": "状態", "settings": "設定", "pins": "ピン配置", "restart": "再起動", "confirm_restart": "今すぐノードを再起動しますか?", "save": "保存", "saved": "保存しました", "failed": "実行できませんでした", "current_password": "現在のパスワード", "new_password": "新しいパスワード", "change_password": "パスワードを変更", "weak_password": "パスワードは使えません: 10文字以上で推測されにくいもの", "not_now": "今はノードを再起動できません", "not_accepted": "値が受け付けられません", "next_start": "変更は次回の起動から有効です", "unconfirmed": "どのピンも基板上で確認されていません", "signal": "信号", "gpio": "GPIO", "used": "ファームウェアで使用", "yes": "はい", "no": "いいえ", "node": "ノード", "health": "健全性", "version": "バージョン", "address": "アドレス", "orders": "受け付ける命令", "not_tried": "このパネルは基板で試されていません", "update": "更新", "image_file": "イメージ (-app.bin)", "signature_file": "署名ファイル (.sig.json)", "send": "送信", "update_done": "受け付けました。ノードは再起動します", "update_refused": "更新は拒否されました", "updates_off": "ノードへのパッケージ送信は無効です (update_direct)", "busy": "別の更新が実行中です", "serial_only": "シリアルポートでのみ変更できます", "readings": "測定値", "simulated": "シミュレーション値: 架空の値であり、何も測定していません", "no_readings": "このノードには現在測定値がありません。シリアル命令 sim についてはドキュメントを参照してください", "s_ok": "正常", "s_warn": "注意", "s_alarm": "警報", "s_unknown": "不明", "n_forward_power_w": "進行波電力", "n_reflected_power_w": "反射波電力", "n_swr": "SWR", "n_pa_temperature_c": "電力段の温度", "n_exhaust_temperature_c": "排気温度", "n_supply_voltage_v": "電源電圧", "n_drain_current_a": "ドレイン電流", "n_consumption_w": "消費電力", "n_level_dbfs": "音声レベル", "n_deviation_khz": "ピーク偏移", "n_pilot_percent": "パイロット注入量", "n_rds_percent": "RDS注入量", "n_silence": "無音", "n_active_source": "使用中の音源", "n_level_primary_dbfs": "レベル (主系)", "n_level_backup_dbfs": "レベル (予備系)", "n_switches": "音源の切替回数", "n_rds_settings": "RDS設定", "n_pi": "PIコード", "n_ps": "局名 (PS)", "n_radiotext": "RadioText", "n_pty": "番組タイプ (PTY)", "n_ptyn": "番組タイプ名", "n_tp": "交通情報局 (TP)", "n_ta": "交通情報放送中 (TA)", "n_stereo": "ステレオ", "v_primary": "主系", "v_backup": "予備系", "v_yes": "はい", "v_no": "いいえ", "v_in_use": "使用中", "v_none": "なし", "v_silent": "無音", "v_audio": "音声あり", "simulation": "シミュレーション", "m_off": "オフ", "m_normal": "正常", "m_swr": "SWR 高", "m_hot": "過熱", "m_supply": "電源電圧低下", "m_tx_off": "送信機オフ", "m_silence": "無音", "m_backup": "予備系", "m_deviation": "偏移過大", "m_pilot": "パイロット異常", "m_interlock": "インターロック開放", "m_mute": "ミュート", "n_frequency_mhz": "周波数", "n_power_setpoint_w": "出力設定値", "n_power_max_w": "ノードの最大値", "n_interlock": "インターロック", "n_muted": "ミュート", "n_fault": "故障", "n_ps_list": "局名リスト", "n_ps_frame": "リストの局名", "n_long_ps": "長い局名", "v_open": "開", "v_closed": "閉", "g_node": "ノードとネットワーク", "g_panel": "パネルと更新", "g_audio": "ネットワークオーディオ", "g_power": "送信出力", "g_other": "その他", "sw_on": "オン", "sw_off": "オフ", "sw_built": "イメージの値", "functions": "このノードの機能", "functions_note": "すぐに反映されます。サーバーから新しい設定が届くと置き換わります。", "k_node_id": "ノード名", "k_ip_address": "IP アドレス（空欄: DHCP）", "k_ip_netmask": "ネットマスク", "k_ip_gateway": "ゲートウェイ", "k_ip_dns": "DNS サーバー", "k_ntp_server": "時刻サーバー", "k_mqtt_uri": "ブローカーのアドレス", "k_web_panel": "Web パネル", "k_panel_sim": "このパネルからのシミュレーション", "k_update_direct": "パッケージ送信による更新", "k_update_github": "GitHub からの更新", "k_github_owner": "リリースの GitHub アカウント", "k_audio_listen": "オーディオを受信", "k_audio_multicast": "マルチキャスト", "k_audio_group": "マルチキャストグループ（経路 A）", "k_audio_group_b": "マルチキャストグループ（経路 B）", "k_audio_redundancy": "第 2 経路（冗長化）", "k_audio_rtcp": "RTCP レポート", "k_audio_ptp": "PTP クロックに追従", "k_audio_ptp_domain": "PTP ドメイン", "k_audio_link_offset_ms": "リンクオフセット (ms)", "k_audio_sap": "告知セッションを使う (SAP)", "k_audio_sap_session": "告知セッション名", "k_audio_jitter_stats": "ジッターを測定", "k_power_control": "出力指令を受け付ける", "k_max_power_w": "このノードの上限 (W)", "k_power_schedule": "ノード独自の出力スケジュール", "k_power_slots": "時間帯 (HH:MM=W, ...)", "k_power_utc_offset_min": "UTC との時差（分）", "c_schedule": "RDS 番組表", "c_now_playing": "「再生中」入力", "c_uecp": "UECP 入力", "c_tp": "交通情報番組 (TP)", "c_ta": "交通情報放送中 (TA)", "c_clock": "時刻 (CT)", "c_ps_mode": "局名 (PS) の切替", "c_ps": "局名 (PS)", "c_radiotext": "ラジオテキスト (RT)", "o_static": "固定", "o_scroll": "スクロール", "o_frames": "名前リストを順に表示", "n_scheduled_power_w": "スケジュールの出力", "n_power_schedule": "ノード独自の出力スケジュール", "v_following": "適用中", "v_no_time": "時刻なし", "v_waiting": "待機中", "confirm_alarm": "緊急警報を放送しますか？受信機が再生中の音を中断することがあります。", "c_tmc": "交通情報 (TMC)", "c_ews": "緊急警報 (EWS)", "c_ews_alarm": "放送中の警報", "n_tmc": "交通情報 (TMC)", "n_ews": "緊急警報 (EWS)", "n_ews_alarm": "放送中の警報", "o_off": "オフ", "o_test": "テスト", "o_alarm": "警報", "v_off": "オフ", "v_test": "テスト", "v_alarm": "警報", "k_power_fallback": "サーバー不在と判定する条件", "k_power_fallback_delay_s": "ノードが引き継ぐまでの時間（秒）", "o_link": "ブローカーとの接続が切れた", "o_silent": "指令が届かない", "n_power_authority": "出力を決めているのは", "v_server": "サーバー", "v_node": "このノード（サーバーなし）", "v_server_waiting": "サーバー（応答なし、待機中）", "v_standby": "待機（予備）"},
  "zh": {"show_secret": "显示", "hide_secret": "隐藏", "title": "节点面板", "password": "密码", "sign_in": "登录", "sign_out": "退出登录", "no_password": "此节点尚未设置密码。请在串口设置: panel password <密码>", "wrong_password": "密码错误", "locked": "密码错误次数过多，请稍后再试", "status": "状态", "settings": "设置", "pins": "引脚图", "restart": "重启", "confirm_restart": "现在重启节点吗？", "save": "保存", "saved": "已保存", "failed": "未执行", "current_password": "当前密码", "new_password": "新密码", "change_password": "修改密码", "weak_password": "密码不被接受：至少10个字符且不易猜测", "not_now": "节点现在无法重启", "not_accepted": "值不被接受", "next_start": "更改将在下次启动时生效", "unconfirmed": "尚无任何引脚在电路板上得到确认", "signal": "信号", "gpio": "GPIO", "used": "固件使用", "yes": "是", "no": "否", "node": "节点", "health": "健康状况", "version": "版本", "address": "地址", "orders": "可接受的指令", "not_tried": "此面板尚未在电路板上试过", "update": "更新", "image_file": "映像 (-app.bin)", "signature_file": "签名文件 (.sig.json)", "send": "发送", "update_done": "已接受，节点将重启", "update_refused": "更新被拒绝", "updates_off": "向节点发送安装包的功能已关闭 (update_direct)", "busy": "另一项更新正在进行", "serial_only": "只能通过串口修改", "readings": "读数", "simulated": "模拟读数: 虚构数值，未进行任何测量", "no_readings": "此节点目前没有读数。串口指令 sim 请参阅文档", "s_ok": "正常", "s_warn": "警告", "s_alarm": "告警", "s_unknown": "未知", "n_forward_power_w": "正向功率", "n_reflected_power_w": "反射功率", "n_swr": "驻波比", "n_pa_temperature_c": "功放级温度", "n_exhaust_temperature_c": "排风温度", "n_supply_voltage_v": "供电电压", "n_drain_current_a": "漏极电流", "n_consumption_w": "功耗", "n_level_dbfs": "音频电平", "n_deviation_khz": "峰值频偏", "n_pilot_percent": "导频注入量", "n_rds_percent": "RDS注入量", "n_silence": "静音", "n_active_source": "当前信号源", "n_level_primary_dbfs": "电平 (主用)", "n_level_backup_dbfs": "电平 (备用)", "n_switches": "信号源切换次数", "n_rds_settings": "RDS设置", "n_pi": "PI码", "n_ps": "电台名称 (PS)", "n_radiotext": "RadioText", "n_pty": "节目类型 (PTY)", "n_ptyn": "节目类型名称", "n_tp": "交通节目 (TP)", "n_ta": "交通播报 (TA)", "n_stereo": "立体声", "v_primary": "主用", "v_backup": "备用", "v_yes": "是", "v_no": "否", "v_in_use": "使用中", "v_none": "无", "v_silent": "静音", "v_audio": "有音频", "simulation": "模拟", "m_off": "关闭", "m_normal": "正常", "m_swr": "驻波比过高", "m_hot": "温度过高", "m_supply": "供电电压过低", "m_tx_off": "发射机关闭", "m_silence": "静音", "m_backup": "备用信号源", "m_deviation": "频偏过大", "m_pilot": "导频故障", "m_interlock": "联锁断开", "m_mute": "已静音", "n_frequency_mhz": "频率", "n_power_setpoint_w": "功率设定值", "n_power_max_w": "节点上限", "n_interlock": "联锁", "n_muted": "静音", "n_fault": "故障", "n_ps_list": "电台名称列表", "n_ps_frame": "列表中的名称", "n_long_ps": "长名称", "v_open": "断开", "v_closed": "闭合", "g_node": "节点与网络", "g_panel": "面板与更新", "g_audio": "网络音频", "g_power": "发射功率", "g_other": "其他", "sw_on": "开", "sw_off": "关", "sw_built": "按固件默认", "functions": "本节点功能", "functions_note": "立即生效。服务器下发的新设置会替换它们。", "k_node_id": "节点名称", "k_ip_address": "IP 地址（留空：DHCP）", "k_ip_netmask": "子网掩码", "k_ip_gateway": "网关", "k_ip_dns": "DNS 服务器", "k_ntp_server": "时间服务器", "k_mqtt_uri": "代理服务器地址", "k_web_panel": "网页面板", "k_panel_sim": "允许面板控制仿真", "k_update_direct": "通过发送更新包升级", "k_update_github": "从 GitHub 升级", "k_github_owner": "发布版本的 GitHub 账户", "k_audio_listen": "接收音频", "k_audio_multicast": "组播", "k_audio_group": "组播地址（路径 A）", "k_audio_group_b": "组播地址（路径 B）", "k_audio_redundancy": "第二路径（冗余）", "k_audio_rtcp": "RTCP 报告", "k_audio_ptp": "跟随 PTP 时钟", "k_audio_ptp_domain": "PTP 域", "k_audio_link_offset_ms": "链路偏移（毫秒）", "k_audio_sap": "使用公告会话 (SAP)", "k_audio_sap_session": "公告会话名称", "k_audio_jitter_stats": "测量抖动", "k_power_control": "接受功率指令", "k_max_power_w": "本节点上限 (W)", "k_power_schedule": "节点功率时间表", "k_power_slots": "时段 (HH:MM=W, ...)", "k_power_utc_offset_min": "与 UTC 的分钟差", "c_schedule": "RDS 节目时间表", "c_now_playing": "“正在播放”输入", "c_uecp": "UECP 输入", "c_tp": "交通节目 (TP)", "c_ta": "交通公告 (TA)", "c_clock": "时钟 (CT)", "c_ps_mode": "台名 (PS) 轮换", "c_ps": "电台名称 (PS)", "c_radiotext": "广播文本 (RT)", "o_static": "固定", "o_scroll": "滚动", "o_frames": "名称列表轮播", "n_scheduled_power_w": "时间表功率", "n_power_schedule": "节点功率时间表", "v_following": "执行中", "v_no_time": "无时间", "v_waiting": "等待中", "confirm_alarm": "要播出紧急警报吗？收音机可能会中断正在播放的内容。", "c_tmc": "交通信息 (TMC)", "c_ews": "紧急警报 (EWS)", "c_ews_alarm": "正在播出的警报", "n_tmc": "交通信息 (TMC)", "n_ews": "紧急警报 (EWS)", "n_ews_alarm": "正在播出的警报", "o_off": "关", "o_test": "测试", "o_alarm": "警报", "v_off": "关", "v_test": "测试", "v_alarm": "警报", "k_power_fallback": "判定服务器离线的条件", "k_power_fallback_delay_s": "节点接管前的等待时间（秒）", "o_link": "与代理服务器断开", "o_silent": "没有下发任何指令", "n_power_authority": "当前功率控制方", "v_server": "服务器", "v_node": "本节点（无服务器）", "v_server_waiting": "服务器（无消息，等待中）", "v_standby": "备用"},
  "pt": {"show_secret": "Mostrar", "hide_secret": "Ocultar", "title": "Painel do nó", "password": "Palavra-passe", "sign_in": "Entrar", "sign_out": "Sair", "no_password": "Este nó ainda não tem palavra-passe. Defina-a na porta série com: panel password <segredo>", "wrong_password": "Palavra-passe errada", "locked": "Demasiadas palavras-passe erradas. Aguarde e tente de novo", "status": "Estado", "settings": "Definições", "pins": "Mapa de pinos", "restart": "Reiniciar", "confirm_restart": "Reiniciar o nó agora?", "save": "Guardar", "saved": "Guardado", "failed": "Não foi feito", "current_password": "Palavra-passe atual", "new_password": "Nova palavra-passe", "change_password": "Alterar palavra-passe", "weak_password": "Palavra-passe não aceite: 10 caracteres ou mais, difícil de adivinhar", "not_now": "O nó não pode reiniciar agora", "not_accepted": "Valor não aceite", "next_start": "Uma alteração é usada a partir do próximo arranque", "unconfirmed": "Nenhum pino foi confirmado numa placa", "signal": "Sinal", "gpio": "GPIO", "used": "Usado pelo firmware", "yes": "sim", "no": "não", "node": "Nó", "health": "Saúde", "version": "Versão", "address": "Endereço", "orders": "Ordens aceites", "not_tried": "Este painel não foi experimentado numa placa", "update": "Atualização", "image_file": "Imagem (-app.bin)", "signature_file": "Ficheiro de assinatura (.sig.json)", "send": "Enviar", "update_done": "Aceite; o nó vai reiniciar", "update_refused": "A atualização foi recusada", "updates_off": "Os pacotes enviados ao nó estão desligados (update_direct)", "busy": "Há outra atualização em curso", "serial_only": "Só se altera pela porta série", "readings": "Leituras", "simulated": "Leituras SIMULADAS: valores inventados, nada é medido", "no_readings": "Este nó não tem leituras agora. Consulte na documentação o comando série: sim", "s_ok": "Correto", "s_warn": "Aviso", "s_alarm": "Alarme", "s_unknown": "Desconhecido", "n_forward_power_w": "Potência direta", "n_reflected_power_w": "Potência refletida", "n_swr": "ROE", "n_pa_temperature_c": "Temperatura do andar de potência", "n_exhaust_temperature_c": "Temperatura do ar de saída", "n_supply_voltage_v": "Tensão de alimentação", "n_drain_current_a": "Corrente de dreno", "n_consumption_w": "Consumo", "n_level_dbfs": "Nível de áudio", "n_deviation_khz": "Desvio de pico", "n_pilot_percent": "Injeção do piloto", "n_rds_percent": "Injeção de RDS", "n_silence": "Silêncio", "n_active_source": "Fonte em uso", "n_level_primary_dbfs": "Nível, fonte principal", "n_level_backup_dbfs": "Nível, fonte de reserva", "n_switches": "Mudanças de fonte", "n_rds_settings": "Definições RDS", "n_pi": "Código PI", "n_ps": "Nome da estação (PS)", "n_radiotext": "RadioText", "n_pty": "Tipo de programa (PTY)", "n_ptyn": "Nome do tipo de programa", "n_tp": "Programa de trânsito (TP)", "n_ta": "Aviso de trânsito (TA)", "n_stereo": "Estéreo", "v_primary": "Principal", "v_backup": "Reserva", "v_yes": "Sim", "v_no": "Não", "v_in_use": "Em uso", "v_none": "Nenhum", "v_silent": "Em silêncio", "v_audio": "Com áudio", "simulation": "Simulação", "m_off": "Desligada", "m_normal": "Normal", "m_swr": "ROE alta", "m_hot": "Demasiado quente", "m_supply": "Alimentação baixa", "m_tx_off": "Emissor desligado", "m_silence": "Silêncio", "m_backup": "Fonte de reserva", "m_deviation": "Desvio excessivo", "m_pilot": "Falha do piloto", "m_interlock": "Encravamento aberto", "m_mute": "Silenciado", "n_frequency_mhz": "Frequência", "n_power_setpoint_w": "Potência pedida", "n_power_max_w": "Máximo do nó", "n_interlock": "Encravamento", "n_muted": "Silêncio forçado", "n_fault": "Falha", "n_ps_list": "Lista de nomes da estação", "n_ps_frame": "Nome da lista", "n_long_ps": "Nome longo", "v_open": "Aberto", "v_closed": "Fechado", "g_node": "Nó e rede", "g_panel": "Painel e atualizações", "g_audio": "Áudio em rede", "g_power": "Potência do emissor", "g_other": "Outros", "sw_on": "Ligado", "sw_off": "Desligado", "sw_built": "Como compilado", "functions": "Funções deste nó", "functions_note": "Usados de imediato. As novas definições do servidor substituem-nos.", "k_node_id": "Nome do nó", "k_ip_address": "Endereço IP (vazio: DHCP)", "k_ip_netmask": "Máscara de rede", "k_ip_gateway": "Gateway", "k_ip_dns": "Servidor DNS", "k_ntp_server": "Servidor de hora", "k_mqtt_uri": "Endereço do broker", "k_web_panel": "Painel web", "k_panel_sim": "Simulação a partir deste painel", "k_update_direct": "Atualizar enviando um pacote", "k_update_github": "Atualizar a partir do GitHub", "k_github_owner": "Conta GitHub das versões", "k_audio_listen": "Receber áudio", "k_audio_multicast": "Multicast", "k_audio_group": "Grupo multicast, caminho A", "k_audio_group_b": "Grupo multicast, caminho B", "k_audio_redundancy": "Segundo caminho (redundância)", "k_audio_rtcp": "Relatórios RTCP", "k_audio_ptp": "Seguir um relógio PTP", "k_audio_ptp_domain": "Domínio PTP", "k_audio_link_offset_ms": "Desfasamento de ligação (ms)", "k_audio_sap": "Usar sessões anunciadas (SAP)", "k_audio_sap_session": "Nome da sessão anunciada", "k_audio_jitter_stats": "Medir o jitter", "k_power_control": "Aceitar ordens de potência", "k_max_power_w": "Máximo deste nó (W)", "k_power_schedule": "Horário de potência próprio", "k_power_slots": "Faixas (HH:MM=W, ...)", "k_power_utc_offset_min": "Minutos em relação a UTC", "c_schedule": "Grelha RDS", "c_now_playing": "Entrada \"a tocar agora\"", "c_uecp": "Entrada UECP", "c_tp": "Programa de trânsito (TP)", "c_ta": "Aviso de trânsito (TA)", "c_clock": "Hora (CT)", "c_ps_mode": "Rotação do nome (PS)", "c_ps": "Nome da emissora (PS)", "c_radiotext": "RadioText (RT)", "o_static": "Fixo", "o_scroll": "Deslizante", "o_frames": "Lista de nomes à vez", "n_scheduled_power_w": "Potência do horário", "n_power_schedule": "Horário de potência próprio", "v_following": "a ser seguido", "v_no_time": "sem hora", "v_waiting": "em espera", "confirm_alarm": "Colocar o aviso de emergência no ar? Os rádios podem interromper o que estão a tocar.", "c_tmc": "Mensagens de trânsito (TMC)", "c_ews": "Avisos de emergência (EWS)", "c_ews_alarm": "Aviso no ar", "n_tmc": "Mensagens de trânsito (TMC)", "n_ews": "Avisos de emergência (EWS)", "n_ews_alarm": "Aviso no ar", "o_off": "Desligado", "o_test": "Teste", "o_alarm": "ALARME", "v_off": "desligado", "v_test": "teste", "v_alarm": "ALARME", "k_power_fallback": "O servidor é dado como ausente quando", "k_power_fallback_delay_s": "Prazo até o nó assumir (s)", "o_link": "se perde a ligação ao broker", "o_silent": "não envia nenhuma ordem", "n_power_authority": "Quem decide a potência", "v_server": "o servidor", "v_node": "este nó (sem servidor)", "v_server_waiting": "o servidor (sem notícias, a aguardar)", "v_standby": "de reserva"}
};
let lang = localStorage.getItem("lang") || (navigator.language || "en").slice(0, 2);
if (!TEXTS[lang]) lang = "en";
const t = (key) => TEXTS[lang][key];
// The name of a reading or of a word it takes: what the node sends when the panel has no text for it.
const named = (prefix, code) => TEXTS[lang][prefix + code] || code;
const UNITS = { mhz: "MHz", w: "W", c: "°C", v: "V", a: "A", khz: "kHz", dbfs: "dBFS", percent: "%" };
const REFRESH_MS = 3000;
let timer = 0;
// The settings, by area; a key that is in none of them is shown under "other".
const GROUPS = {
  g_node: ["node_id", "ip_address", "ip_netmask", "ip_gateway", "ip_dns", "ntp_server", "mqtt_uri"],
  g_panel: ["web_panel", "panel_sim", "update_direct", "update_github", "github_owner"],
  g_audio: ["audio_listen", "audio_multicast", "audio_group", "audio_group_b", "audio_redundancy", "audio_rtcp", "audio_ptp",
    "audio_ptp_domain", "audio_link_offset_ms", "audio_sap", "audio_sap_session", "audio_jitter_stats"],
  g_power: ["power_control", "max_power_w", "power_schedule", "power_slots", "power_utc_offset_min",
    "power_fallback", "power_fallback_delay_s"],
};
const SWITCHES = ["update_direct", "update_github", "audio_listen", "web_panel", "panel_sim", "power_control", "power_schedule"];
// Settings chosen from a list of words.
const SETTING_CHOICES = { power_fallback: ["link", "silent"] };
// Switches that can also be left as the image was built.
const BUILT_SWITCHES = ["audio_multicast", "audio_redundancy", "audio_rtcp", "audio_ptp", "audio_sap", "audio_jitter_stats"];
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
  if (type === "password") eye(label, input);
  return input;
}
// Every secret field has this button: it shows what is typed and hides it again.
function eye(label, input) {
  const box = make("div", null, null);
  box.className = "secret";
  label.parentNode.insertBefore(box, label);
  box.appendChild(label);
  const toggle = make("button", t("show_secret"), box);
  toggle.type = "button";
  toggle.className = "eye";
  toggle.setAttribute("aria-pressed", "false");
  toggle.addEventListener("click", () => {
    const show = input.type === "password";
    input.type = show ? "text" : "password";
    toggle.textContent = t(show ? "hide_secret" : "show_secret");
    toggle.setAttribute("aria-pressed", String(show));
  });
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
    // "ps_frame_3": the third name of the list.
    const frame = /^ps_frame_([0-9]+)$/.exec(reading.name);
    make("span", frame ? t("n_ps_frame") + " " + frame[1] : named("n_", reading.name), tile).className = "name";
    const unit = UNITS[reading.name.slice(reading.name.lastIndexOf("_") + 1)];
    // Texts of a station are shown as they are, never translated.
    const text = frame || ["ps", "radiotext", "ptyn", "long_ps"].includes(reading.name);
    const value = make("span", text ? reading.value : named("v_", reading.value), tile);
    value.className = "value";
    if (unit && reading.value !== "-") make("small", " " + unit, value);
    if (reading.state) make("span", named("s_", reading.state), tile).className = "state";
  });
}

// A switch or a list as a <select>, a free value as an <input>.
function control(parent, kind, value, choices) {
  if (kind === "text") {
    const input = make("input", null, parent);
    input.value = value;
    return input;
  }
  const select = make("select", null, parent);
  choices.forEach(([code, text]) => { make("option", text, select).value = code; });
  select.value = value;
  return select;
}
const onOff = () => [["0", t("sw_off")], ["1", t("sw_on")]];

function drawSettings(box, stored) {
  const rest = Object.keys(stored.settings).filter((key) => !Object.values(GROUPS).some((keys) => keys.includes(key)));
  Object.entries(Object.assign({}, GROUPS, { g_other: rest })).forEach(([group, keys]) => {
    const present = keys.filter((key) => key in stored.settings);
    if (!present.length) return;
    make("h3", t(group), box);
    const list = make("table", null, box);
    present.forEach((key) => {
      const line = row(list, [named("k_", key)]);
      line.firstChild.title = key;
      const cell = make("td", null, line);
      const listed = SETTING_CHOICES[key];
      const kind = listed || SWITCHES.includes(key) || BUILT_SWITCHES.includes(key) ? "choice" : "text";
      const choices = listed ? listed.map((code) => [code, named("o_", code)])
        : BUILT_SWITCHES.includes(key) ? [["", t("sw_built")]].concat(onOff()) : onOff();
      const input = control(cell, kind, stored.settings[key], choices);
      input.setAttribute("aria-label", named("k_", key));
      if (stored.serial_only.includes(key)) {
        input.readOnly = true;
        make("td", t("serial_only"), line).className = "note";
        return;
      }
      button(make("td", null, line), "save", async () => { say(""); await api("/api/settings", { key: key, value: input.value }); say("saved"); });
    });
  });
}

// The functions of the node: drawn again after each change, so that what is shown is what the node holds.
async function drawControls(box) {
  const data = await api("/api/controls");
  box.parentElement.hidden = !data.controls.length;
  box.replaceChildren();
  const list = make("table", null, box);
  data.controls.forEach((item) => {
    const name = named("c_", item.name);
    const line = row(list, [name]);
    const choices = item.kind === "switch" ? onOff() : item.choices.map((code) => [code, named("o_", code)]);
    const input = control(make("td", null, line), item.kind === "text" ? "text" : "choice", item.value, choices);
    input.setAttribute("aria-label", name);
    button(make("td", null, line), "save", async () => {
      say("");
      const body = { name: item.name, value: input.value };
      if (item.name.endsWith("_alarm") && input.value !== "off") {
        if (!confirm(t("confirm_alarm"))) return;
        body.confirm = "yes";
      }
      try {
        await api("/api/control", body);
        say("saved");
      } finally {
        await drawControls(box);
      }
    });
  });
}

// The choice stays where it is while the readings are drawn again.
function drawSimulation(select, sim) {
  select.parentElement.hidden = !sim;
  if (!sim || document.activeElement === select) return;
  if (select.options.length !== sim.modes.length) {
    select.replaceChildren();
    sim.modes.forEach((mode) => { make("option", named("m_", mode), select).value = mode; });
  }
  select.value = sim.mode;
}

async function refreshReadings(box, select) {
  try {
    const data = await api("/api/readings");
    drawReadings(box, data);
    drawSimulation(select, data.sim);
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
  const choice = make("label", t("simulation") + " ", readings);
  choice.hidden = true;
  const select = make("select", null, choice);
  const box = make("div", null, readings);
  select.addEventListener("change", () => {
    say("");
    api("/api/sim", { mode: select.value }).then(() => { select.blur(); return refreshReadings(box, select); }).catch(failure);
  });
  await refreshReadings(box, select);
  clearInterval(timer);
  timer = setInterval(() => refreshReadings(box, select), REFRESH_MS);

  const status = section("status");
  const table = make("table", null, status);
  row(table, [t("node"), now.identity.node_id + " (" + now.identity.component + ")"]);
  row(table, [t("version"), now.identity.version + " " + now.identity.board]);
  row(table, [t("health"), [now.status.health].concat(now.health_messages).join(", ")]);
  row(table, [t("address"), now.address]);
  row(table, [t("orders"), ["identify", "restart"].concat(now.capabilities).join(", ")]);
  button(status, "restart", async () => { if (confirm(t("confirm_restart"))) await api("/api/restart", {}); });
  button(status, "sign_out", async () => { await api("/api/logout", {}); say(""); await show(); });

  const functions = section("functions");
  functions.className = "wide";
  make("p", t("functions_note"), functions).className = "note";
  await drawControls(make("div", null, functions));

  const settings = section("settings");
  settings.className = "wide";
  make("p", t("next_start"), settings).className = "note";
  drawSettings(settings, stored);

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
