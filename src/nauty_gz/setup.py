from setuptools import find_packages, setup

package_name = 'nauty_gz'
data_files = []

data_files.append(('share/ament_index/resource_index/packages', ['resource/' + package_name]))
data_files.append(('share/' + package_name + '/launch', ['launch/nauty_launch.py']))
data_files.append(('share/' + package_name + '/launch', ['launch/nauty_with_esp32.launch.py']))
data_files.append(('share/' + package_name + '/urdf', ['urdf/nauty.urdf']))
data_files.append(('share/' + package_name + '/rviz', ['rviz/nauty.rviz']))
data_files.append(('share/' + package_name + '/worlds', ['worlds/underwater.sdf']))
data_files.append(('share/' + package_name + '/models/nauty', ['models/nauty/model.config']))
data_files.append(('share/' + package_name + '/models/nauty', ['models/nauty/model.sdf']))
data_files.append(('share/' + package_name + '/models/nauty', ['models/nauty/base_link.STL']))
data_files.append(('share/' + package_name + '/models/nauty', ['models/nauty/Direccion_Link.STL']))
data_files.append(('share/' + package_name + '/models/nauty', ['models/nauty/Helice_Link.STL']))
data_files.append(('share/' + package_name, ['package.xml']))

setup(
    name=package_name,
    version='1.0.0',
    packages=find_packages(exclude=['test']),
    data_files=data_files,
    install_requires=['setuptools'],
    zip_safe=True,
    maintainer='Nauty Team',
    maintainer_email='nauty@example.com',
    description='Nauty robot para Gazebo Ignition y control real',
    license='Apache-2.0',
    entry_points={
        'console_scripts': [
            'nauty_controller = nauty_gz.nauty_controller:main',
            'nauty_teleop = nauty_gz.nauty_teleop:main',
            'esp32_bridge = nauty_gz.esp32_bridge:main',
            'nauty_master = nauty_gz.nauty_master_controller:main',
        ],
    },
)