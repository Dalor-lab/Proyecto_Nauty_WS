#!/usr/bin/env python3
import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
import subprocess
import math


class NautyController(Node):
    def __init__(self):
        super().__init__('nauty_controller')
        
        self.cmd_vel_sub = self.create_subscription(Twist, '/nauty/cmd_vel', self.cmd_vel_cb, 10)
        
        self.linear_x = 0.0
        self.angular_z = 0.0
        self.x = 0.0
        self.y = 0.0
        self.yaw = 0.0
        
        self.timer = self.create_timer(0.1, self.update_position)
        self.get_logger().info('🤖 Controller listo')
    
    def cmd_vel_cb(self, msg):
        self.linear_x = msg.linear.x
        self.angular_z = msg.angular.z
        self.get_logger().info(f'📡 Cmd: lin={self.linear_x:.2f} ang={self.angular_z:.2f}')
    
    def update_position(self):
        if abs(self.linear_x) < 0.01 and abs(self.angular_z) < 0.01:
            return
        
        dt = 0.1
        
        self.x += self.linear_x * math.cos(self.yaw) * dt
        self.y += self.linear_x * math.sin(self.yaw) * dt
        self.yaw += self.angular_z * dt
        
        qz = math.sin(self.yaw / 2.0)
        qw = math.cos(self.yaw / 2.0)
        
        req = f'name: "nauty" position {{ x: {self.x:.3f} y: {self.y:.3f} z: 0.15 }} orientation {{ x: 0 y: 0 z: {qz:.3f} w: {qw:.3f} }}'
        
        cmd = ['ign', 'service', '-s', '/world/underwater_world/set_pose',
               '--reqtype', 'ignition.msgs.Pose',
               '--reptype', 'ignition.msgs.Boolean',
               '--timeout', '200',
               '--req', req]
        
        subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main(args=None):
    rclpy.init(args=args)
    node = NautyController()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()
