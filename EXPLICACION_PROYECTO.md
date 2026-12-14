JUAN DAVID OVALLE REYES juovaller@unal.edu.co
JUAN PABLO VIVAZ 

# Sistema de monitoreo en tiempo real para el transporte de aguas residuales

## Resumen

Este proyecto utiliza la información y la tecnología para mitigar y prevenir los problemas típicos del transporte de aguas residuales. Para ello se desarrolló un **sistema de monitoreo en tiempo real con generación de informes**, implementado sobre un **prototipo de sistema de alcantarillado** que simula dos situaciones frecuentes en redes reales: el rebalse de un pozo de inspección y la fuga de agua residual al medio ambiente.

## Situaciones que simula el prototipo

### 1. Rebalse en pozo de inspección

Ocurre por obstrucción de la tubería o por un flujo de agua demasiado alto. Es el caso que se ve en las calles cuando el agua residual sale por las tapas de alcantarilla.

### 2. Fuga (exfiltración)

Es la salida del agua residual de la tubería hacia el medio ambiente. A diferencia del rebalse, no siempre es visible, por lo que detectarla a tiempo permite repararla antes de que cause un daño mayor.

## Cómo funciona

### Detección por diferencia de caudales

Se ubican **sensores de caudal** en puntos estratégicos de la tubería. Al comparar las lecturas entre puntos, el sistema detecta diferencias que indican una posible **fuga** (se pierde agua entre dos puntos) o una posible **obstrucción** (el caudal cae aguas abajo).

### Medición de niveles

Se usan **sensores ultrasónicos HC-SR04** para medir el nivel del agua en dos lugares:

- El **pozo de inspección**.
- El **centro de redistribución de aguas**.

### Centro de redistribución de aguas

Los sistemas de alcantarillado ya necesitan puntos de bombeo. Este proyecto aprovecha uno de ellos y le da un nuevo uso: **redistribuir el agua** que iba hacia un tramo con problemas hacia otro tramo sin problemas y con capacidad para manejarla. De esta forma se evita el rebalse.

### Respuesta ante cada situación

| Situación | Respuesta del sistema |
|---|---|
| **Rebalse** | Las bombas redirigen el agua del tramo con problemas a un tramo con capacidad disponible, evitando que el pozo se desborde. |
| **Fuga** | El sistema avisa de la posibilidad de fuga y deja un reporte, lo que permite localizar y reparar el problema. |

## Arquitectura del sistema

	ARDUINO				ESP32					COMPUTADOR
control de bombas y		comunicación intermedia entre		menú interactivo para el usuario 
lecturas de nivel		computador y Arduino por wifi		visualización de datos (monitoreo)

### Hardware

- **Arduino UNO:** controla las bombas.
- **ESP32:** lee los 4 sensores de caudal y el módulo de reloj en tiempo real (RTC), y aporta la conexión WiFi.
- **Sensores de caudal (x4):** ubicados en puntos estratégicos de la tubería.
- **Sensores HC-SR04:** miden el nivel de agua en el pozo de inspección y en el centro de redistribución.
- **Módulo de reloj en tiempo real:** marca la fecha y hora de cada lectura y evento.
- **Bombas de agua:** permiten redistribuir el flujo entre tramos.

### Comunicación

- El **Arduino UNO** se comunica con la **ESP32** por **UART**.
- Se aprovecha el **WiFi de la ESP32** para controlarla desde un portátil y, a través de ella, controlar también el Arduino. Así, todo el sistema se opera de forma remota desde el portátil.

## Software en el portátil

El programa del portátil ofrece:

- **Menú interactivo** que se maneja con el teclado.
- **Activación de los casos** de prueba (rebalse y fuga).
- **Monitoreo en tiempo real** de las lecturas del sistema.
- **Control manual de las bombas.**
- **Generación de informes** en formato CSV.
- **Alertas visuales y sonoras:** al detectar una situación anómala, el programa emite una alerta sonora usando archivos de audio `.wav` ya almacenados.

## Generación de informes

El informe se produce en dos etapas:

1. El programa del portátil genera un **CSV en bruto**, no pensado para leerse directamente.
2. Un **segundo programa** reestructura ese archivo y produce un **CSV listo para visualizar** como tabla en Excel o en la herramienta que prefiera el usuario.

Separar ambos pasos responde a un criterio de **modularidad**: si se agregan nuevas lecturas o nuevos tramos de tubería, basta con adaptar el programa de reestructuración sin tocar el sistema de monitoreo.

## Resumen de características

- Monitoreo en tiempo real de caudal y nivel de agua.
- Detección de posibles fugas y obstrucciones por diferencia de caudales.
- Prevención de rebalses mediante redistribución de aguas entre tramos.
- Control remoto vía WiFi desde un portátil.
- Control manual y automático de bombas.
- Alertas visuales y sonoras.
- Informes en CSV, modulares y fáciles de adaptar a nuevos tramos o lecturas.
