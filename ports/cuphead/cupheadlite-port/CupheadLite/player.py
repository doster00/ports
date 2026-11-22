#!/usr/bin/env python3
"""Janela unica em tela cheia (Qt6 WebEngine, eglfs/KMS) que abre o jogo em http://127.0.0.1.
Uso: player.py URL   (o argumento 'chl-game' na URL e o marcador usado pelo recover.sh)
SELECT+START (console.log 'CHL_EXIT' vindo do shim) fecha o jogo."""
import os, sys

os.environ.setdefault('QT_QPA_PLATFORM', 'eglfs')
os.environ.setdefault('QT_QPA_EGLFS_INTEGRATION', 'eglfs_kms')
os.environ.setdefault('QT_QPA_EGLFS_ALWAYS_SET_MODE', '1')
os.environ.setdefault('QT_QPA_EGLFS_KMS_ATOMIC', '1')
# Chromium sem sandbox: sem user namespaces neste firmware; so carrega o jogo local (autorizado pelo usuario)
flags = ['--no-sandbox', '--ignore-gpu-blocklist', '--enable-gpu-rasterization', '--enable-zero-copy',
         '--autoplay-policy=no-user-gesture-required', '--disable-features=MediaRouter,TranslateUI',
         '--renderer-process-limit=1', '--js-flags=--max-old-space-size=384']
os.environ['QTWEBENGINE_CHROMIUM_FLAGS'] = ' '.join(flags) + ' ' + os.environ.get('CHL_CHROMIUM_FLAGS', '')

from PyQt6.QtCore import QUrl
from PyQt6.QtWebEngineCore import QWebEnginePage, QWebEngineProfile, QWebEngineSettings
from PyQt6.QtWebEngineWidgets import QWebEngineView
from PyQt6.QtWidgets import QApplication


class Page(QWebEnginePage):
    def javaScriptConsoleMessage(self, level, msg, line, src):
        print('[js]', msg, flush=True)
        if msg.strip() == 'CHL_EXIT':
            QApplication.quit()


app = QApplication(sys.argv)
app.setOverrideCursor(app.overrideCursor() or __import__('PyQt6.QtGui', fromlist=['QCursor']).QCursor(__import__('PyQt6.QtCore', fromlist=['Qt']).Qt.CursorShape.BlankCursor))
home = os.environ.get('HOME', '.')
profile = QWebEngineProfile('chl', app)
profile.setPersistentStoragePath(os.path.join(home, '.local/share/chl-storage'))
profile.setCachePath(os.path.join(home, '.cache/chl'))
s = profile.settings()
s.setAttribute(QWebEngineSettings.WebAttribute.PlaybackRequiresUserGesture, False)
s.setAttribute(QWebEngineSettings.WebAttribute.ShowScrollBars, False)
view = QWebEngineView()
view.setPage(Page(profile, view))
view.load(QUrl(sys.argv[1] if len(sys.argv) > 1 else 'http://127.0.0.1:8765/index.html?chl-game'))
view.showFullScreen()
shot = os.environ.get('CHL_SHOT')  # CHL_SHOT=/tmp/x  => salva /tmp/x-<s>.png aos 12s e 30s (diagnostico)
if shot:
    from PyQt6.QtCore import QTimer
    for sec in (12, 30):
        QTimer.singleShot(sec * 1000, lambda sec=sec: print('[shot]', view.grab().save('%s-%d.png' % (shot, sec)), flush=True))
sys.exit(app.exec())
