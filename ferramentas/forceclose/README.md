# Force Close (dArkOS)

START + L3 fecha tudo o que foi aberto depois do boot e volta ao EmulationStation, para ports que não saem
com SELECT+START ou travam a tela. Liga e desliga em Opções → Ferramentas → Force Close; o serviço sobe
sozinho a cada boot depois de ativado.

- `tools/Force Close.sh`: a entrada no menu Ferramentas.
- `tools/forceclose/`: o vigia (`forceclose.py`), o serviço systemd e a configuração padrão.
- Instalação e opções: `tools/forceclose/LEIA-ME.txt` e `COMO-INSTALAR.txt`.

Autor: doster00. Nossos scripts.
