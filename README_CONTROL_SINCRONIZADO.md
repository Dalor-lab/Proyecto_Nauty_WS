# 🚤 NAUTY - Control Físico + Simulación Sincronizada

## 📋 Descripción del Sistema

Este sistema permite controlar **simultáneamente** el robot físico Nauty y su simulación en Gazebo usando el mismo control ESP32.

### Arquitectura

```
Control ESP32 (NautyControlFinal.ino)
        │
        │ UDP (WiFi)
        │ Puerto 9999
        ├─────────────────┬──────────────────┐
        │                 │                  │
        ▼                 ▼                  ▼
Maestro ESP32      ESP32 Bridge        (Opcional)
(Hardware Real)    (ROS2 Node)         Otros sistemas
        │                 │
        │                 │
        ▼                 ▼
  Motor + Servo      Gazebo Ignition
  (Físico)           (Simulación)
```

**Flujo de datos:**
1. Control envía comandos UDP: `"linear,angular"` (valores -1.0 a 1.0)
2. Maestro recibe y controla hardware físico
3. Bridge ROS2 recibe los mismos comandos y controla simulación
4. Ambos se mueven en sincronía

---

## 🔧 Modificaciones Realizadas

### 1. **esp32_bridge.py** (ACTUALIZADO)
- ✅ Ahora escucha en puerto **9999** (antes 8888)
- ✅ Escala velocidades normalizadas (-1 a 1) a velocidades reales
- ✅ Usa threading para no bloquear ROS2
- ✅ Logging mejorado con estado y contadores
- ✅ Parámetros configurables

### 2. **nauty_with_esp32.launch.py** (NUEVO)
- ✅ Launch file completo que incluye:
  - Gazebo con mundo submarino
  - Controlador del robot
  - Bridge ESP32
- ✅ Parámetros configurables desde línea de comandos

---

## 🚀 Instalación y Compilación

### 1. Compilar el workspace

```bash
cd ~/Nauty_Gazebo_WS
colcon build --symlink-install
source install/setup.bash
```

### 2. Verificar instalación

```bash
ros2 pkg list | grep nauty_gz
```

Deberías ver: `nauty_gz`

```bash
ros2 run nauty_gz --help
```

Ejecutables disponibles:
- `nauty_controller`
- `nauty_teleop`
- `esp32_bridge` ← Este es el nuevo bridge
- `nauty_master`

---

## 🎮 Uso del Sistema

### Opción 1: Launch Completo (Recomendado)

Ejecuta TODO en un solo comando:

```bash
ros2 launch nauty_gz nauty_with_esp32.launch.py
```

Esto iniciará:
- Gazebo Ignition con simulación
- Controlador del robot
- Bridge ESP32 escuchando en puerto 9999

### Opción 2: Componentes Separados

Si prefieres ejecutar por separado:

**Terminal 1 - Gazebo:**
```bash
ros2 launch nauty_gz nauty_launch.py
```

**Terminal 2 - Bridge ESP32:**
```bash
ros2 run nauty_gz esp32_bridge
```

### Opción 3: Con Parámetros Personalizados

```bash
ros2 launch nauty_gz nauty_with_esp32.launch.py \
    udp_port:=9999 \
    max_linear_vel:=3.0 \
    max_angular_vel:=4.0 \
    enable_logging:=true
```

**Parámetros disponibles:**
- `udp_port`: Puerto UDP (default: 9999)
- `max_linear_vel`: Velocidad lineal máxima en m/s (default: 2.0)
- `max_angular_vel`: Velocidad angular máxima en rad/s (default: 3.0)
- `enable_logging`: Mostrar logs detallados (default: true)

---

## 📡 Configuración de Red

### Requisitos de Red

1. **Control ESP32** y **Computadora con ROS2** deben estar en la **misma red WiFi**
2. Verifica que no haya firewall bloqueando el puerto 9999

### Verificar Conexión

**En el ESP32 Control**, el Serial Monitor debe mostrar:
```
📤 Enviando: 0.50,0.30 → 192.168.43.73:9999 [OK]
```

**En ROS2**, deberías ver:
```
[esp32_bridge]: 🎮 Nueva conexión desde: 192.168.43.XXX:XXXXX
[esp32_bridge]: 🎮 Comando #20: L=1.00 m/s | A=1.50 rad/s
```

### Troubleshooting de Red

1. **Verificar IP de la computadora:**
```bash
ip addr show | grep inet
```

2. **Probar conectividad:**
```bash
# Escuchar manualmente en puerto 9999
nc -ul 9999
```

3. **Enviar comando de prueba desde otra terminal:**
```bash
echo "0.5,0.3" | nc -u COMPUTADORA_IP 9999
```

---

## 🧪 Pruebas del Sistema

### Test 1: Verificar Bridge Standalone

```bash
ros2 run nauty_gz esp32_bridge --ros-args -p enable_logging:=true
```

Deberías ver:
```
==============================================================
  🚤 NAUTY ESP32 Bridge - Control Sincronizado
==============================================================
📡 Escuchando comandos UDP en puerto: 9999
📤 Publicando en topic: /nauty/cmd_vel
⚙️  Velocidad lineal máxima: 2.0 m/s
⚙️  Velocidad angular máxima: 3.0 rad/s
==============================================================
✅ Bridge iniciado - Esperando comandos del control...
```

### Test 2: Enviar Comandos Manualmente

```bash
# Terminal 1: Bridge
ros2 run nauty_gz esp32_bridge

# Terminal 2: Monitor cmd_vel
ros2 topic echo /nauty/cmd_vel

# Terminal 3: Enviar comando
echo "0.8,0.5" | nc -u localhost 9999
```

Deberías ver mensajes Twist en el terminal 2.

### Test 3: Sistema Completo

1. Enciende el **Control ESP32**
2. Enciende el **Maestro ESP32**
3. Ejecuta ROS2:
```bash
ros2 launch nauty_gz nauty_with_esp32.launch.py
```
4. Mueve los joysticks del control
5. Observa que:
   - El robot físico se mueve
   - El robot en Gazebo se mueve igual
   - Los logs muestran los comandos recibidos

---

## 📊 Monitoreo del Sistema

### Ver topics activos
```bash
ros2 topic list
```

Deberías ver:
- `/nauty/cmd_vel` ← Comandos de velocidad
- `/imu/data` ← Datos IMU
- `/model/nauty/odometry` ← Odometría de Gazebo

### Monitorear velocidades en tiempo real
```bash
ros2 topic echo /nauty/cmd_vel
```

### Ver frecuencia de publicación
```bash
ros2 topic hz /nauty/cmd_vel
```

Debería ser ~20 Hz (comando cada 50ms).

### Grabar datos para análisis
```bash
ros2 bag record /nauty/cmd_vel /model/nauty/odometry
```

---

## ⚙️ Configuración Avanzada

### Cambiar Escalado de Velocidades

Edita directamente en el código o usa parámetros:

```python
# En esp32_bridge.py (líneas 26-27)
self.declare_parameter('max_linear_vel', 2.0)   # ← Cambiar aquí
self.declare_parameter('max_angular_vel', 3.0)  # ← Cambiar aquí
```

O por línea de comandos:
```bash
ros2 run nauty_gz esp32_bridge --ros-args \
    -p max_linear_vel:=1.5 \
    -p max_angular_vel:=2.5
```

### Cambiar Topic de Publicación

```bash
ros2 run nauty_gz esp32_bridge --ros-args \
    -p cmd_vel_topic:=/mi_robot/cmd_vel
```

### Desactivar Logging Detallado

```bash
ros2 launch nauty_gz nauty_with_esp32.launch.py enable_logging:=false
```

---

## 🔍 Solución de Problemas

### Problema: "Bridge no recibe comandos"

**Síntomas:**
```
⏳ Esperando comandos del control ESP32...
```

**Soluciones:**
1. Verifica que Control y PC estén en la misma red
2. Verifica IP del Maestro en `NautyControlFinal.ino` (línea 16)
3. Verifica que el puerto sea 9999
4. Desactiva firewall temporalmente

### Problema: "Gazebo no se mueve"

**Verifica:**
```bash
# ¿El bridge está publicando?
ros2 topic hz /nauty/cmd_vel

# ¿El controlador está escuchando?
ros2 node list
```

**Solución:**
```bash
# Reinicia el controlador
ros2 lifecycle set /nauty_controller configure
ros2 lifecycle set /nauty_controller activate
```

### Problema: "Movimiento muy lento/rápido"

Ajusta parámetros de velocidad:
```bash
ros2 launch nauty_gz nauty_with_esp32.launch.py \
    max_linear_vel:=1.0 \
    max_angular_vel:=2.0
```

### Problema: "Delay entre físico y simulación"

Esto es normal debido a:
- Latencia de red WiFi
- Procesamiento de Gazebo
- Física simulada

**Para minimizar:**
1. Usa conexión WiFi fuerte
2. Aumenta frecuencia de envío en Control (línea 69):
```cpp
const int commandInterval = 30;  // Era 50, ahora 30ms
```

---

## 📝 Código del Control (Referencia)

### NautyControlFinal.ino

El control envía comandos cada 50ms:

```cpp
// Formato: "linear,angular"
// Ejemplo: "0.50,0.30"
//   linear:  0.50 = 50% adelante
//   angular: 0.30 = 30% derecha
```

**Variables clave:**
- `linear_vel`: -1.0 (atrás) a 1.0 (adelante)
- `angular_vel`: -1.0 (izquierda) a 1.0 (derecha)

### Nauty_Maestro_Servo_Directo.ino

El maestro recibe y aplica:

```cpp
// Escalado para motor
int pwm = map((int)(vel * 100), 0, 100, ESC_CENTER, ESC_MAX);

// Escalado para servo 270°
float angle = 135.0 + (angular * 135.0);  // 0° a 270°
```

---

## 🎯 Próximos Pasos

### Mejoras Sugeridas

1. **Telemetría bidireccional:**
   - Enviar estado de Gazebo de vuelta al Control
   - Mostrar posición GPS simulada

2. **Sincronización de cámara:**
   - Transmitir video de cámara simulada
   - Mostrar en pantalla TFT del Control

3. **Modo de prueba:**
   - Grabar trayectorias en Gazebo
   - Reproducir en robot físico

4. **Interfaz gráfica:**
   - Panel de control web con RViz2
   - Visualizar robot físico y simulado juntos

---

## 📚 Recursos

### Documentación ROS2
- [ROS2 Humble Docs](https://docs.ros.org/en/humble/)
- [Gazebo Ignition](https://gazebosim.org/docs)

### Archivos Importantes
- `/src/nauty_gz/nauty_gz/esp32_bridge.py` - Bridge UDP-ROS2
- `/src/nauty_gz/launch/nauty_with_esp32.launch.py` - Launch completo
- `/src/nauty_gz/nauty_gz/nauty_controller.py` - Controlador Gazebo

---

## 📧 Soporte

Para problemas o preguntas:
1. Revisa esta documentación
2. Verifica logs con `enable_logging:=true`
3. Usa `ros2 topic echo` para debug
4. Revisa conexión de red

---

**¡Disfruta controlando tu Nauty en físico y simulación! 🚤🌊**
