# Dosificación

## Decidido

- La demo usa nutrientes y corrector de pH reales.

## Lógica en modo Automático

1. Si la EC está por debajo del mínimo, dosifica nutriente A y después B.
2. Espera a que se mezcle y vuelve a medir.
3. Con la EC en rango, si el pH está por encima del máximo, dosifica corrector.
4. Espera y vuelve a medir. Repite de a una dosis hasta entrar en rango.

Primero se corrige la EC porque los nutrientes también modifican el pH.

No dosifica si la circulación está detenida, el nivel está bajo, hay una calibración en curso o se llegó al límite diario.

Si la EC queda por encima del máximo, o el pH por debajo del mínimo, el equipo solo avisa: no tiene con qué corregirlo.

## A definir

- Cantidad por dosis, espera de mezcla y límite diario.
- Producto de nutrientes y de corrector, y caudal de las bombas.

## Emergencia: equipo sin hora

Dosifica con la misma lógica y las mismas protecciones, con estos cambios:

- El límite es la mitad del máximo diario.
- Las dosis ya aplicadas se conservan: un corte de luz no pone la cuenta en cero.
- El cupo se renueva cada 24 horas de funcionamiento, contadas por el propio equipo.
- Cuando recibe la hora vuelve a la normalidad y suma lo dosificado a la cuenta del día.
