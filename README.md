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

## Integración para tiendas

El gateway reenvía las rutas `/api/v1/stores`, `/api/v1/stores/*`, `/api/v1/catalog/*` y `/api/v1/qr/*` a Store Catalog.

- [Guía de integración](http://127.0.0.1:8088/docs) con pasos para registrar una tienda, obtener la clave, publicar por SKU y emitir QR.
- [Swagger UI](http://127.0.0.1:8088/swagger) para probar las operaciones y [OpenAPI JSON](http://127.0.0.1:8088/openapi.json) para importar el contrato en un cliente HTTP.

La compilación copia `docs/` junto al ejecutable. Despliega ambos juntos. La guía y Swagger usan el origen del gateway que los sirve. Para probar con servicios reales en local, ejecuta `./run-local-stack.ps1 -WithStores` desde la raíz de Mirage. Puedes consultar la documentación al iniciar solo el gateway. Para una integración externa, sirve el gateway mediante HTTPS y configura la landing con la URL pública de `/docs`.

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

Para incluir Store Catalog, usa `./run-local-stack.ps1 -WithStores`. El lanzador muestra las URLs de la guía y Swagger cuando el gateway responde. Con `-All` incluye también Social Interaction y Avatar SAM. Antes, configura `social-interaction-service/.env` a partir de su `.env.example` y prepara el entorno `.sam-venv` de Avatar SAM. Puedes combinar cualquiera de estos modos con `-OpenApp`.

Si los servicios ya están activos, ejecutar `./mirage-mobile/run-local.ps1 -UseGateway`. En Android Emulator, agregar `-Device emulator-5554` (ajustar al ID de `flutter devices`). Para un build de release, usar `USE_API_GATEWAY=true` y un `API_BASE_URL` HTTPS.

## Configuración

El proceso escucha por defecto en `127.0.0.1:8088`. Copia `.env.example` a `.env` junto a `run.ps1` para cambiar `GATEWAY_HOST`, `GATEWAY_PORT` o los destinos. El archivo usa una asignación `GATEWAY_NOMBRE=valor` por línea y admite comentarios en líneas que empiezan con `#`. Las variables ya definidas en el entorno del proceso tienen prioridad.

`run.ps1` carga `.env` automáticamente si existe. Para usar un archivo específico, ejecuta `./run.ps1 -EnvFile .env.production` desde esta carpeta. `run-local-stack.ps1` usa el puerto de `api-gateway/.env` con la misma prioridad del entorno. Si arrancas el ejecutable directamente, define las variables en el entorno del proceso.

En producción, asigna a cada `GATEWAY_*_ORIGIN` la dirección interna de su servicio desplegado, con esquema y puerto si corresponde, como `http://iam:8080`. Usa orígenes completos sin ruta ni barra final. Si el proxy HTTPS y el gateway corren en contenedores distintos, configura `GATEWAY_HOST=0.0.0.0` para que el proxy pueda alcanzarlo por la red interna. Los tiempos máximos se expresan en segundos.

| Destino | Origen | Tiempo máximo |
|---|---|---|
| IAM | `GATEWAY_IAM_ORIGIN` | `GATEWAY_IAM_TIMEOUT` (15 s) |
| Digital Closet | `GATEWAY_CLOSET_ORIGIN` | `GATEWAY_CLOSET_TIMEOUT` (18 s) |
| Inicio de visualización | Mismo origen de Digital Closet | `GATEWAY_VISUALIZATION_TIMEOUT` (55 s) |
| Recommendation | `GATEWAY_RECOMMENDATION_ORIGIN` | `GATEWAY_RECOMMENDATION_TIMEOUT` (170 s) |
| Social Interaction | `GATEWAY_SOCIAL_ORIGIN` | `GATEWAY_SOCIAL_TIMEOUT` (55 s) |
| Virtual Try-On | `GATEWAY_TRYON3D_ORIGIN` | `GATEWAY_TRYON3D_TIMEOUT` (285 s) |
| Store Catalog | `GATEWAY_STORE_ORIGIN` | `GATEWAY_STORE_TIMEOUT` (50 s) |

Para habilitar 3D, arrancar Virtual Try-On en modo integrado con `DC_API_URL` configurada y establecer `GATEWAY_TRYON3D_ENABLED=true` antes de iniciar el gateway. Ese modo hace que Virtual Try-On compruebe la propiedad de la prenda con Digital Closet. La visualización de outfits se ejecuta dentro de Digital Closet. Avatar SAM se mantiene como un servicio local separado.
