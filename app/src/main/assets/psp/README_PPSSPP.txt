=====================================================
  CRIPTA DE LAGRIMAS - Proyecto Homebrew PSP / PPSSPP
=====================================================

Este archivo ZIP contiene el codigo fuente real en C para PSP
(compatible con PSPSDK) listo para compilar un EBOOT.PBP que
se ejecuta directamente en PPSSPP o en una consola PSP real.

ARCHIVOS INCLUIDOS:
  - main.c        Codigo fuente completo del juego (480x272)
  - Makefile      Script oficial de compilacion PSPSDK
  - ICON0.PNG     Icono oficial XMB (144x80)
  - PIC1.PNG      Fondo oficial XMB (480x272)
  - .github/workflows/build-psp.yml  Compilacion automatica en GitHub

CONTROLES EN PSP / PPSSPP:
  - Stick analogico / D-Pad: Moverse
  - Triangulo / Circulo / X / Cuadrado: Disparar lagrimas (4 direcciones)
  - R: Colocar bomba
  - START: Reiniciar / Comenzar partida
  - HOME: Salir al menu de PPSSPP

OPCION 1: COMPILAR GRATIS EN GITHUB ACTIONS (SIN INSTALAR NADA)
  1. Crea un repositorio nuevo en github.com
  2. Sube el contenido de este ZIP al repositorio
     (asegurate de incluir la carpeta .github/workflows/build-psp.yml)
  3. Ve a la pestana "Actions" -> "Build PSP EBOOT.PBP" -> "Run workflow"
  4. Al terminar, descarga el artefacto "CriptaDeLagrimas-PSP" con EBOOT.PBP

OPCION 2: COMPILAR EN TU PC CON DOCKER
  docker run --rm -v "$PWD:/src" -w /src pspdev/pspdev:latest make

OPCION 3: COMPILAR CON PSPSDK LOCAL
  Instala pspdev (https://github.com/pspdev/pspdev) y ejecuta:
    make

COMO JUGAR EN PPSSPP (ANDROID):
  1. Copia el archivo EBOOT.PBP en:
       /PSP/GAME/CriptaDeLagrimas/EBOOT.PBP
  2. Abre PPSSPP -> Juegos -> selecciona "Cripta de Lagrimas".
=====================================================
