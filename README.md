# McSkin para PS4

App homebrew (PKG) para PS4 con jailbreak: sube tu skin desde el telefono e instalala en Minecraft Bedrock.
Basada en [McStore](https://github.com/Y4ll/Store-Mods-Ps4) por Y4ll.

**Estado: experimental.**

## Uso
1. Instala `McSkin.pkg` en la PS4.
2. Abre Minecraft y, sin cerrarlo, abre McSkin.
3. En el telefono (misma wifi) abre la direccion que muestra la app, elige tu PNG (64x64 o 128x128) y toca **Crear paquete**.
4. En la PS4 elige la skin y pulsa **X**.
5. En Minecraft activa el paquete en Ajustes > Recursos globales (quiza haya que reiniciar el juego).
6. En el Vestidor usa Steve o Alex, segun los brazos de tu skin.

**L3** busca una versión nueva y la descarga a `/data/pkg`.

Al abrir la versión nueva, la app borra de `/data/pkg` el PKG ya instalado.

**Cuadrado** quita el paquete de Minecraft. **Triángulo** (dos veces) borra la skin de la app.

Tras instalar, cierra Minecraft y ábrelo de nuevo para ver el paquete.

## Seguridad

- Para subir hace falta el PIN de 6 cifras de la pantalla; tras 5 fallos se bloquea 1 minuto.
- Máximo 4 MB por archivo y 50 skins.
- La página va por HTTP dentro de tu red. La descarga de actualizaciones usa HTTPS pero **no verifica el certificado** (igual que McStore).

## Limitacion
El paquete cambia el modelo de jugador en tu pantalla: los demas jugadores que veas tambien tendran tu skin.

## Probar sin el PKG
Abre `web/index.html` en el telefono (con internet): descarga el `.mcpack`, que puedes subir con McStore.
