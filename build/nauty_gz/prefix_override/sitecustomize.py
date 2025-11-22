import sys
if sys.prefix == '/usr':
    sys.real_prefix = sys.prefix
    sys.prefix = sys.exec_prefix = '/home/dalor/Downloads/Nauty_Gazebo_WS/install/nauty_gz'
