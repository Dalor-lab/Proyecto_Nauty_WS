#!/bin/bash
# Script de ayuda rápida para Nauty

# Colores
GREEN='\033[0;32m'
BLUE='\033[0;34m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m' # No Color

echo -e "${BLUE}=====================================${NC}"
echo -e "${BLUE}  🚤 NAUTY - Script de Ayuda Rápida${NC}"
echo -e "${BLUE}=====================================${NC}\n"

# Función de ayuda
show_help() {
    echo -e "${GREEN}Uso: ./nauty_helper.sh [comando]${NC}\n"
    echo "Comandos disponibles:"
    echo "  build      - Compilar el workspace"
    echo "  launch     - Ejecutar sistema completo (Gazebo + Bridge)"
    echo "  bridge     - Ejecutar solo el bridge ESP32"
    echo "  test       - Probar bridge con comando manual"
    echo "  monitor    - Monitorear topic /nauty/cmd_vel"
    echo "  status     - Ver estado del sistema"
    echo "  clean      - Limpiar compilación"
    echo "  help       - Mostrar esta ayuda"
    echo ""
}

# Cambiar al directorio del workspace
cd "$(dirname "$0")"

case "$1" in
    build)
        echo -e "${YELLOW}🔨 Compilando workspace...${NC}"
        colcon build --symlink-install
        echo -e "${GREEN}✅ Compilación completada${NC}"
        echo -e "${YELLOW}📝 No olvides hacer: source install/setup.bash${NC}"
        ;;
    
    launch)
        echo -e "${YELLOW}🚀 Ejecutando sistema completo...${NC}"
        source install/setup.bash
        ros2 launch nauty_gz nauty_with_esp32.launch.py
        ;;
    
    bridge)
        echo -e "${YELLOW}📡 Ejecutando solo bridge ESP32...${NC}"
        source install/setup.bash
        ros2 run nauty_gz esp32_bridge --ros-args -p enable_logging:=true
        ;;
    
    test)
        echo -e "${YELLOW}🧪 Enviando comando de prueba...${NC}"
        echo "0.5,0.3" | nc -u localhost 9999
        echo -e "${GREEN}✅ Comando enviado: linear=0.5, angular=0.3${NC}"
        ;;
    
    monitor)
        echo -e "${YELLOW}📊 Monitoreando /nauty/cmd_vel...${NC}"
        echo -e "${YELLOW}   Presiona Ctrl+C para salir${NC}\n"
        source install/setup.bash
        ros2 topic echo /nauty/cmd_vel
        ;;
    
    status)
        echo -e "${YELLOW}📊 Estado del sistema:${NC}\n"
        source install/setup.bash
        
        echo -e "${BLUE}Nodos activos:${NC}"
        ros2 node list 2>/dev/null || echo "  Ninguno"
        
        echo -e "\n${BLUE}Topics activos:${NC}"
        ros2 topic list 2>/dev/null | grep nauty || echo "  Ninguno"
        
        echo -e "\n${BLUE}Frecuencia de cmd_vel:${NC}"
        timeout 3 ros2 topic hz /nauty/cmd_vel 2>/dev/null || echo "  No disponible"
        ;;
    
    clean)
        echo -e "${YELLOW}🧹 Limpiando compilación...${NC}"
        rm -rf build/ install/ log/
        echo -e "${GREEN}✅ Limpieza completada${NC}"
        ;;
    
    help|--help|-h|"")
        show_help
        ;;
    
    *)
        echo -e "${RED}❌ Comando desconocido: $1${NC}\n"
        show_help
        exit 1
        ;;
esac
