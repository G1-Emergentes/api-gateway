# Mirage API Gateway

Gateway HTTP en C++17 y Drogon. Flutter puede usar un único origen para IAM, Digital Closet, visualización, Recommendation y Social Interaction. Los servicios conservan sus contratos y validan la sesión y la propiedad de los recursos.

| Rutas | Destino local |
|---|---|
| `/api/v1/auth/*`, `/api/v1/profiles[/…]` | IAM en `:8080` |
| `/api/v1/garments[/…]`, `/api/v1/outfits[/…]`, `/api/v1/outfit-visualizations[/…]` | Digital Closet en `:8081` |
| `/api/v1/recommendations[/…]`, `/api/v1/conversations[/…]`, `/api/v1/outfit-examples/search` | Recommendation en `:8085` |
| `/api/v1/social/me`, `/api/v1/social/people[/…]`, `/api/v1/social/posts[/…]`, `/api/v1/social/comments/{id}` | Social Interaction en `:8083` |
| `/api/v1/try-on/garments/…` (opcional) | Virtual Try-On en `:8000` |

`GET /health` comprueba que el gateway responde. Las rutas habilitadas están en `Routes.cpp`. Los errores HTTP de los servicios se conservan. Una conexión fallida devuelve `502` y un tiempo de espera agotado devuelve `504`.

## Ejecutar en Windows

Desde el terminal de desarrollo x64 de Visual Studio, en esta carpeta:

```powershell
cmake --preset x64-debug -DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build --preset x64-debug
ctest --preset x64-debug
./run.ps1
```

La suite HTTP usa Python 3, servicios simulados y conexiones de loopback. CTest la marca como omitida si el entorno bloquea esas conexiones. Para arrancar el stack y abrir Flutter con el gateway, ejecutar desde la raíz de Mirage:

```powershell
./run-local-stack.ps1 -OpenApp
```

Para iniciar también Social Interaction, configura `social-interaction-service/.env` a partir de su `.env.example` y ejecuta `./run-local-stack.ps1 -OpenApp -WithSocial`. El gateway reenvía el token de IAM al servicio social.

Si los servicios ya están activos, ejecutar `./mirage-mobile/run-local.ps1 -UseGateway`. En Android Emulator, agregar `-Device emulator-5554` (ajustar al ID de `flutter devices`). Para un build de release, usar `USE_API_GATEWAY=true` y un `API_BASE_URL` HTTPS.

## Configuración

El proceso escucha en `127.0.0.1:8088`. Se puede cambiar con `GATEWAY_HOST` y `GATEWAY_PORT`. Los destinos se configuran como orígenes completos sin ruta.

| Destino | Origen | Tiempo máximo |
|---|---|---|
| IAM | `GATEWAY_IAM_ORIGIN` | `GATEWAY_IAM_TIMEOUT` (15 s) |
| Digital Closet | `GATEWAY_CLOSET_ORIGIN` | `GATEWAY_CLOSET_TIMEOUT` (18 s) |
| Inicio de visualización | Mismo origen de Digital Closet | `GATEWAY_VISUALIZATION_TIMEOUT` (55 s) |
| Recommendation | `GATEWAY_RECOMMENDATION_ORIGIN` | `GATEWAY_RECOMMENDATION_TIMEOUT` (170 s) |
| Social Interaction | `GATEWAY_SOCIAL_ORIGIN` | `GATEWAY_SOCIAL_TIMEOUT` (55 s) |
| Virtual Try-On | `GATEWAY_TRYON3D_ORIGIN` | `GATEWAY_TRYON3D_TIMEOUT` (285 s) |

Para habilitar 3D, arrancar Virtual Try-On en modo integrado con `DC_API_URL` configurada y establecer `GATEWAY_TRYON3D_ENABLED=true` antes de iniciar el gateway. Ese modo hace que Virtual Try-On compruebe la propiedad de la prenda con Digital Closet. El worker de imágenes y Avatar SAM se mantienen como servicios locales separados.
