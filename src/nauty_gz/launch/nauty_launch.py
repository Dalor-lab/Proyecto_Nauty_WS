#!/usr/bin/env python3
import os
from launch import LaunchDescription
from launch.actions import ExecuteProcess, SetEnvironmentVariable
from launch_ros.actions import Node
from ament_index_python.packages import get_package_share_directory


def generate_launch_description():
    pkg_nauty = get_package_share_directory('nauty_gz')
    world_file = os.path.join(pkg_nauty, 'worlds', 'underwater.sdf')
    models_path = os.path.join(pkg_nauty, 'models')
    urdf_file = os.path.join(pkg_nauty, 'urdf', 'nauty.urdf')
    rviz_config = os.path.join(pkg_nauty, 'rviz', 'nauty.rviz')
    
    # Leer URDF
    with open(urdf_file, 'r') as f:
        robot_desc = f.read()
    
    set_gazebo_model_path = SetEnvironmentVariable('IGN_GAZEBO_RESOURCE_PATH', models_path)
    
    gazebo = ExecuteProcess(cmd=['ign', 'gazebo', world_file], output='screen')
    
    controller = Node(
        package='nauty_gz',
        executable='nauty_controller',
        name='nauty_controller',
        output='screen'
    )
    
    esp32_bridge = Node(
        package='nauty_gz',
        executable='esp32_bridge',
        name='esp32_bridge',
        output='screen'
    )
    
    robot_state_publisher = Node(
        package='robot_state_publisher',
        executable='robot_state_publisher',
        name='robot_state_publisher',
        output='screen',
        parameters=[{'robot_description': robot_desc}]
    )
    
    joint_state_publisher = Node(
        package='joint_state_publisher',
        executable='joint_state_publisher',
        name='joint_state_publisher',
        output='screen'
    )
    
    rviz = Node(
        package='rviz2',
        executable='rviz2',
        name='rviz2',
        arguments=['-d', rviz_config],
        output='screen'
    )
    
    return LaunchDescription([
        set_gazebo_model_path,
        gazebo,
        controller,
        esp32_bridge,
        robot_state_publisher,
        joint_state_publisher,
        rviz,
    ])