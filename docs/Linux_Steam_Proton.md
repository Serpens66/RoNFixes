# RoNFixes unter Linux mit Steam

Dieses Vorschaupaket ist für Linux x86‑64 mit nativ installiertem Steam vorgesehen. Es verwendet **Rise of Nations Extended Edition**, Steam-App **287450**, Build **14787288**, und die Proton-Umgebung aus der Steam-Installation. Voraussetzung ist, dass das Spiel in diesem Steam-Client normal spielbar ist.

1. Das `.tar.gz`-Archiv mit dem Dateimanager entpacken.
2. Steam öffnen und anmelden. Ein laufendes Rise of Nations regulär beenden.
3. Im entpackten Ordner `Start-RoNFixes` doppelklicken. Falls der Dateimanager fragt, **Ausführen** wählen.

Der Starter enthält seine eigene Laufzeit. Er findet Proton und die passende Steam Linux Runtime in den Steam-Bibliotheken. Falls Steam ein Kompatibilitätswerkzeug noch herunterladen muss, öffnet der Starter den Steam-Dialog. Nach dem Download kannst du `Start-RoNFixes` erneut öffnen. [Valve Steam Runtime](https://github.com/ValveSoftware/steam-runtime) · [Valve Proton](https://github.com/ValveSoftware/Proton/blob/proton_11.0/docs/DEBUGGING-LINUX.md#L293-L305)

Beim ersten Start wird eine private Kopie des Spiels angelegt. Der Starter verwendet einen eigenen Proton-Prefix und speichert Protokolle unter `$XDG_STATE_HOME/ronfixes/14787288` beziehungsweise `~/.local/state/ronfixes/14787288`. Für den normalen ungepatchten Start beende RoNFixes und klicke in Steam auf **Spielen**.

Die Startlogik wurde offline geprüft. Der vollständige Ablauf vom Doppelklick bis zur Multiplayer-Lobby auf einem Linux-Rechner mit Steam und Proton steht noch aus. Steam als Flatpak oder Snap ist für diesen Starter nicht freigegeben.
