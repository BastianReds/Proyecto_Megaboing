# Proyecto: [Megaboing] (clon estilo Megabonk)

## Contexto
- Unreal Engine 5.9, proyecto C++.
- Roguelite 3D en tercera persona: movimiento con momentum, armas
  automáticas, oleadas de enemigos, XP y mejoras, cofres y jefe final.

## División de trabajo
- Claude: solo modifica `Source/` y `Config/`.
- Usuario: arte y `Content/` (modelos, animaciones, VFX, sonido, Blueprints).
- Nunca editar archivos binarios (`.uasset`, `.umap`).
- Si hace falta arte, un socket o un nombre de animación, pedírmelo
  en lugar de inventarlo.

## Arquitectura
- Lógica en C++; todo ajustable con `UPROPERTY(EditAnywhere, BlueprintReadWrite)`.
- Armas, enemigos y mejoras como Data Assets (`UPrimaryDataAsset`).
- Yo creo Blueprints hijos de las clases C++ para asignar el arte.

## Convenciones
- Prefijos de Unreal: A (actores), U (objetos), F (structs), E (enums).
- Prefijo de clases del proyecto: `Mega` (ej. `AMegaPlayerCharacter`).
- Comentarios en español, nombres de código en inglés.

## Compilación
- Motor en: `C:\Program Files\Epic Games\UE_5.9`
- Compilar (target `Proyecto_MegaboingEditor`, Win64 Development), desde PowerShell:
  ```powershell
  & "C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" Proyecto_MegaboingEditor Win64 Development "-Project=C:\Users\Basti\Documents\Art Projects\Proyecto_Megaboing\Proyecto_Megaboing.uproject" -WaitMutex -NoHotReloadFromIDE
  ```
- La compilación es correcta si termina con `Result: Succeeded` (código de salida 0).
- Si el editor está abierto con Live Coding activo, la compilación externa
  falla: cerrar el editor o compilar con Ctrl+Alt+F11 dentro del editor.
- Compilar y corregir errores antes de dar una tarea por terminada.

## Flujo
- Un paso pequeño y jugable a la vez.
- Commit de Git antes de empezar cada paso nuevo.