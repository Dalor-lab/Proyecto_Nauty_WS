#!/usr/bin/env python3
"""
ESP32 Bridge - Sincroniza Control Físico con Gazebo
====================================================
Escucha los comandos UDP del control (puerto 9999) y los reenvía
a Gazebo, permitiendo que la simulación se mueva al mismo tiempo
que el robot físico.
"""
import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
import socket
import threading


class ESP32Bridge(Node):
    def __init__(self):
        super().__init__('esp32_bridge')
        
        # Parámetros configurables
        self.declare_parameter('udp_port', 9999)
        self.declare_parameter('cmd_vel_topic', '/nauty/cmd_vel')
        self.declare_parameter('max_linear_vel', 2.0)
        self.declare_parameter('max_angular_vel', 3.0)
        self.declare_parameter('enable_logging', True)
        
        udp_port = self.get_parameter('udp_port').value
        cmd_vel_topic = self.get_parameter('cmd_vel_topic').value
        self.max_linear = self.get_parameter('max_linear_vel').value
        self.max_angular = self.get_parameter('max_angular_vel').value
        self.enable_logging = self.get_parameter('enable_logging').value
        
        # Publicador de cmd_vel para Gazebo
        self.cmd_vel_pub = self.create_publisher(Twist, cmd_vel_topic, 10)
        
        # Socket UDP
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind(('0.0.0.0', udp_port))
        
        self.get_logger().info('='*60)
        self.get_logger().info('  🚤 NAUTY ESP32 Bridge - Control Sincronizado  '.center(60))
        self.get_logger().info('='*60)
        self.get_logger().info(f'📡 Escuchando comandos UDP en puerto: {udp_port}')
        self.get_logger().info(f'📤 Publicando en topic: {cmd_vel_topic}')
        self.get_logger().info(f'⚙️  Velocidad lineal máxima: {self.max_linear} m/s')
        self.get_logger().info(f'⚙️  Velocidad angular máxima: {self.max_angular} rad/s')
        self.get_logger().info('='*60)
        self.get_logger().info('✅ Bridge iniciado - Esperando comandos del control...\n')
        
        # Thread para recibir UDP sin bloquear ROS
        self.running = True
        self.udp_thread = threading.Thread(target=self.udp_listener, daemon=True)
        self.udp_thread.start()
        
        # Contadores y estado
        self.cmd_count = 0
        self.last_linear = 0.0
        self.last_angular = 0.0
        self.last_addr = None
        
        # Timer para reporte de estado
        self.create_timer(5.0, self.print_status)
    
    def udp_listener(self):
        """Thread que escucha comandos UDP continuamente"""
        self.get_logger().info('👂 Thread UDP iniciado')
        
        while self.running:
            try:
                data, addr = self.sock.recvfrom(1024)
                message = data.decode('utf-8').strip()
                
                # Parse "linear,angular" (valores normalizados -1.0 a 1.0)
                parts = message.split(',')
                if len(parts) == 2:
                    try:
                        linear_norm = float(parts[0])  # -1.0 a 1.0
                        angular_norm = float(parts[1])  # -1.0 a 1.0
                        
                        # Escalar a velocidades reales
                        linear_vel = linear_norm * self.max_linear
                        angular_vel = angular_norm * self.max_angular
                        
                        # Publicar a Gazebo
                        self.publish_cmd_vel(linear_vel, angular_vel)
                        
                        # Actualizar estado
                        self.cmd_count += 1
                        self.last_linear = linear_vel
                        self.last_angular = angular_vel
                        
                        if self.last_addr != addr:
                            self.get_logger().info(f'🎮 Nueva conexión desde: {addr[0]}:{addr[1]}')
                            self.last_addr = addr
                        
                        # Log opcional
                        if self.enable_logging and self.cmd_count % 20 == 0:
                            self.get_logger().info(
                                f'🎮 Comando #{self.cmd_count}: '
                                f'L={linear_vel:.2f} m/s | A={angular_vel:.2f} rad/s'
                            )
                        
                    except ValueError as e:
                        self.get_logger().warn(f'⚠️  Valores inválidos: {message} - {e}')
                else:
                    self.get_logger().warn(f'⚠️  Formato inválido: {message}')
                
            except Exception as e:
                if self.running:
                    self.get_logger().error(f'❌ Error UDP: {e}')
    
    def publish_cmd_vel(self, linear, angular):
        """Publica comando de velocidad a Gazebo"""
        msg = Twist()
        msg.linear.x = linear
        msg.angular.z = angular
        
        self.cmd_vel_pub.publish(msg)
    
    def print_status(self):
        """Imprime estado periódicamente"""
        if self.cmd_count > 0:
            self.get_logger().info(
                f'📊 Estado: {self.cmd_count} comandos recibidos | '
                f'Última vel: L={self.last_linear:.2f} A={self.last_angular:.2f}'
            )
        else:
            self.get_logger().info('⏳ Esperando comandos del control ESP32...')
    
    def destroy_node(self):
        """Limpieza al cerrar"""
        self.running = False
        self.sock.close()
        self.get_logger().info('🛑 ESP32 Bridge detenido')
        super().destroy_node()


def main(args=None):
    rclpy.init(args=args)
    node = ESP32Bridge()
    
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()
