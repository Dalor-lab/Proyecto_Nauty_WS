#!/usr/bin/env python3
import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
from std_msgs.msg import String, Bool
import socket
import subprocess
import math


class NautyMasterController(Node):
    def __init__(self):
        super().__init__('nauty_master_controller')
        
        # Parámetros
        self.declare_parameter('mode', 'sim')  # 'sim' o 'real'
        self.declare_parameter('esp32_ip', '192.168.43.100')  # Ajustar IP de ESP32-CAM
        
        self.mode = self.get_parameter('mode').value
        self.esp32_ip = self.get_parameter('esp32_ip').value
        
        # Suscriptor a comandos
        self.cmd_vel_sub = self.create_subscription(
            Twist, '/nauty/cmd_vel', self.cmd_vel_callback, 10)
        
        # Publicador de estado
        self.status_pub = self.create_publisher(String, '/nauty/status', 10)
        
        # Servicio para cambiar modo
        # ros2 topic pub /nauty/mode_switch std_msgs/msg/String "data: 'real'"
        self.mode_sub = self.create_subscription(
            String, '/nauty/mode_switch', self.mode_switch_callback, 10)
        
        # Socket UDP para robot real
        self.sock_real = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock_real.settimeout(0.1)
        
        # Socket para recibir telemetría
        self.sock_telemetry = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock_telemetry.bind(('0.0.0.0', 9998))
        self.sock_telemetry.settimeout(0.1)
        
        # Para simulación (set_pose)
        self.x = 0.0
        self.y = 0.0
        self.yaw = 0.0
        
        # Timer para actualización
        self.timer = self.create_timer(0.1, self.update_loop)
        
        # Variables de comando
        self.linear_x = 0.0
        self.angular_z = 0.0
        
        self.get_logger().info(f'🚤 Nauty Master Controller iniciado')
        self.get_logger().info(f'   Modo: {self.mode}')
        if self.mode == 'real':
            self.get_logger().info(f'   ESP32-CAM IP: {self.esp32_ip}')
    
    def cmd_vel_callback(self, msg):
        """Recibir comandos de velocidad"""
        self.linear_x = msg.linear.x
        self.angular_z = msg.angular.z
        
        self.get_logger().info(f'📡 Cmd: L={self.linear_x:.2f} A={self.angular_z:.2f}')
    
    def mode_switch_callback(self, msg):
        """Cambiar entre simulación y real"""
        new_mode = msg.data.lower()
        
        if new_mode in ['sim', 'real']:
            self.mode = new_mode
            self.get_logger().info(f'🔄 Modo cambiado a: {self.mode}')
            
            # Reset posición si cambia a sim
            if self.mode == 'sim':
                self.x = 0.0
                self.y = 0.0
                self.yaw = 0.0
        else:
            self.get_logger().warn(f'⚠️  Modo inválido: {new_mode}')
    
    def update_loop(self):
        """Loop principal de actualización"""
        
        if self.mode == 'sim':
            self.update_simulation()
        elif self.mode == 'real':
            self.update_real_robot()
        
        # Recibir telemetría del robot real
        self.receive_telemetry()
        
        # Publicar estado
        self.publish_status()
    
    def update_simulation(self):
        """Actualizar simulación en Gazebo"""
        if abs(self.linear_x) < 0.01 and abs(self.angular_z) < 0.01:
            return
        
        dt = 0.1
        
        # Cinemática
        self.x += self.linear_x * math.cos(self.yaw) * dt
        self.y += self.linear_x * math.sin(self.yaw) * dt
        self.yaw += self.angular_z * dt
        
        # Quaternion
        qz = math.sin(self.yaw / 2.0)
        qw = math.cos(self.yaw / 2.0)
        
        # Enviar a Gazebo
        req = f'name: "nauty" position {{ x: {self.x:.3f} y: {self.y:.3f} z: 0.15 }} orientation {{ x: 0 y: 0 z: {qz:.3f} w: {qw:.3f} }}'
        
        cmd = ['ign', 'service', '-s', '/world/underwater_world/set_pose',
               '--reqtype', 'ignition.msgs.Pose',
               '--reptype', 'ignition.msgs.Boolean',
               '--timeout', '200',
               '--req', req]
        
        subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    
    def update_real_robot(self):
        """Enviar comandos al robot real"""
        # Crear mensaje UDP
        message = f"{self.linear_x:.2f},{self.angular_z:.2f}"
        
        try:
            self.sock_real.sendto(message.encode(), (self.esp32_ip, 9999))
        except Exception as e:
            self.get_logger().error(f'Error enviando a ESP32: {e}')
    
    def receive_telemetry(self):
        """Recibir telemetría del robot real"""
        if self.mode != 'real':
            return
        
        try:
            data, addr = self.sock_telemetry.recvfrom(1024)
            telemetry = data.decode('utf-8').strip()
            
            # Parse "OK,linear,angular,rssi"
            parts = telemetry.split(',')
            if len(parts) >= 4 and parts[0] == 'OK':
                rssi = parts[3]
                self.get_logger().info(f'📶 Telemetría: RSSI={rssi}dBm', throttle_duration_sec=2.0)
        
        except socket.timeout:
            pass
        except Exception as e:
            pass
    
    def publish_status(self):
        """Publicar estado del sistema"""
        msg = String()
        msg.data = f"Mode:{self.mode},Linear:{self.linear_x:.2f},Angular:{self.angular_z:.2f}"
        self.status_pub.publish(msg)


def main(args=None):
    rclpy.init(args=args)
    node = NautyMasterController()
    
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()
