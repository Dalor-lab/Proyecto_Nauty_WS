# archivo: nauty_planar_controller.py
import math
import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
from ros_gz_interfaces.srv import SetEntityPose
from geometry_msgs.msg import Pose
from builtin_interfaces.msg import Time

class PlanarController(Node):
    def __init__(self, entity_name='nauty', z_ref=0.15, rate_hz=20.0):
        super().__init__('nauty_planar_controller')
        self.entity_name = entity_name
        self.z_ref = z_ref
        self.dt = 1.0 / rate_hz
        self.x = 0.0
        self.y = 0.0
        self.yaw = 0.0
        self.v = 0.0
        self.w = 0.0

        self.cli = self.create_client(SetEntityPose, '/world/default/set_pose')
        while not self.cli.wait_for_service(timeout_sec=1.0):
            self.get_logger().info('Esperando /world/default/set_pose...')

        self.sub = self.create_subscription(Twist, '/cmd_vel', self.cmd_cb, 10)
        self.timer = self.create_timer(self.dt, self.update)

    def cmd_cb(self, msg: Twist):
        self.v = float(msg.linear.x)
        self.w = float(msg.angular.z)

    def update(self):
        # Integración cinemática unicíclo en el plano
        self.x += self.v * math.cos(self.yaw) * self.dt
        self.y += self.v * math.sin(self.yaw) * self.dt
        self.yaw += self.w * self.dt

        req = SetEntityPose.Request()
        req.entity.name = self.entity_name
        req.entity.type = req.entity.ENTITY_MODEL  # 0 si no está definido

        req.pose.position.x = self.x
        req.pose.position.y = self.y
        req.pose.position.z = self.z_ref

        # Cuaternión de yaw únicamente
        cy = math.cos(self.yaw * 0.5)
        sy = math.sin(self.yaw * 0.5)
        req.pose.orientation.x = 0.0
        req.pose.orientation.y = 0.0
        req.pose.orientation.z = sy
        req.pose.orientation.w = cy

        # Tiempo opcional (se puede omitir)
        req.time = Time(sec=0, nanosec=0)

        self.cli.call_async(req)

def main():
    rclpy.init()
    node = PlanarController(entity_name='nauty', z_ref=0.15, rate_hz=30.0)
    rclpy.spin(node)
    node.destroy_node()
    rclpy.shutdown()

if __name__ == '__main__':
    main()
