#!/usr/bin/env python3
"""
Nauty Teleop - Control por teclado simple
"""

import rclpy
from rclpy.node import Node
from std_msgs.msg import Float64
import sys
import tty
import termios


class NautyTeleop(Node):
    def __init__(self):
        super().__init__('nauty_teleop')
        
        # Publicadores
        self.thruster_pub = self.create_publisher(Float64, '/nauty/thruster_cmd', 10)
        self.steering_pub = self.create_publisher(Float64, '/nauty/steering_cmd', 10)
        
        # Estado
        self.thruster_power = 0.0
        self.steering_angle = 0.0
        self.thruster_inc = 0.1
        self.steering_inc = 0.2
        
        # Terminal
        self.settings = termios.tcgetattr(sys.stdin)
        
        # Timer para publicar
        self.timer = self.create_timer(0.05, self.publish_commands)
        
        self.print_instructions()
        self.get_logger().info('⌨️  Nauty Teleop iniciado')
    
    def print_instructions(self):
        print("\n" + "="*50)
        print("🚤 CONTROL DE NAUTY".center(50))
        print("="*50)
        print("\n🎮 CONTROLES:")
        print("  W - Aumentar potencia")
        print("  X - Reducir potencia")
        print("  S - Stop")
        print("  A - Izquierda")
        print("  D - Derecha")
        print("  C - Centrar")
        print("  Q - Salir")
        print("="*50 + "\n")
    
    def get_key(self):
        tty.setraw(sys.stdin.fileno())
        key = sys.stdin.read(1)
        termios.tcsetattr(sys.stdin, termios.TCSADRAIN, self.settings)
        return key
    
    def publish_commands(self):
        thruster_msg = Float64()
        thruster_msg.data = self.thruster_power
        self.thruster_pub.publish(thruster_msg)
        
        steering_msg = Float64()
        steering_msg.data = self.steering_angle
        self.steering_pub.publish(steering_msg)
    
    def run(self):
        try:
            print("✅ Listo. Presiona teclas...\n")
            
            while rclpy.ok():
                key = self.get_key()
                
                if key.lower() == 'q':
                    print("\n🛑 Saliendo...")
                    break
                elif key.lower() == 'w':
                    self.thruster_power = min(1.0, self.thruster_power + self.thruster_inc)
                    print(f"\r🔋 Motor: {int(self.thruster_power*100)}%  |  🎯 Dirección: {int(self.steering_angle*50)}°   ", end='')
                elif key.lower() == 'x':
                    self.thruster_power = max(-1.0, self.thruster_power - self.thruster_inc)
                    print(f"\r🔋 Motor: {int(self.thruster_power*100)}%  |  🎯 Dirección: {int(self.steering_angle*50)}°   ", end='')
                elif key.lower() == 's':
                    self.thruster_power = 0.0
                    print(f"\r🔋 Motor: STOP  |  🎯 Dirección: {int(self.steering_angle*50)}°   ", end='')
                elif key.lower() == 'a':
                    self.steering_angle = min(2.0, self.steering_angle + self.steering_inc)
                    print(f"\r🔋 Motor: {int(self.thruster_power*100)}%  |  🎯 Dirección: {int(self.steering_angle*50)}°   ", end='')
                elif key.lower() == 'd':
                    self.steering_angle = max(-2.0, self.steering_angle - self.steering_inc)
                    print(f"\r🔋 Motor: {int(self.thruster_power*100)}%  |  🎯 Dirección: {int(self.steering_angle*50)}°   ", end='')
                elif key.lower() == 'c':
                    self.steering_angle = 0.0
                    print(f"\r🔋 Motor: {int(self.thruster_power*100)}%  |  🎯 Dirección: CENTRADO   ", end='')
        
        except Exception as e:
            self.get_logger().error(f'Error: {e}')
        finally:
            self.thruster_power = 0.0
            self.steering_angle = 0.0
            self.publish_commands()
            termios.tcsetattr(sys.stdin, termios.TCSADRAIN, self.settings)
            print("\n")


def main(args=None):
    rclpy.init(args=args)
    node = NautyTeleop()
    
    try:
        node.run()
    except KeyboardInterrupt:
        print("\n🛑 Interrumpido")
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()
