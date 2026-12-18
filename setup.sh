
#!/usr/bin/env bash
set -euo pipefail

# ============================================================
# iot-sim-lab - Debian/Ubuntu Setup
# ============================================================

echo "=== iot-sim-lab setup ==="

# Check OS
if [[ ! -f /etc/debian_version ]]; then
    echo "Error: This script requires Debian or Ubuntu."
    exit 1
fi

# Update package lists
echo
echo ">>> Updating package lists..."
sudo apt update

# Install system dependencies
echo
echo ">>> Installing dependencies..."

sudo apt install -y \
    build-essential \
    cmake \
    git \
    docker.io \
    docker-compose-v2 \
    mosquitto-clients \
    clang-format-18 \
    clang-tidy-18 \
    nlohmann-json3-dev \
    libpaho-mqttpp-dev \
    libpaho-mqtt-dev \
    python3-pip \
    python3-venv

# Docker group
echo
echo ">>> Configuring Docker..."

if ! getent group docker > /dev/null; then
    sudo groupadd docker
fi

if ! id -nG "$USER" | grep -qw docker; then
    sudo usermod -aG docker "$USER"
    echo "Added $USER to docker group."
    echo "Please log out and back in for this to take effect."
fi

# Pre-commit
echo
echo ">>> Setting up pre-commit..."

if command -v pre-commit &> /dev/null; then
    echo "pre-commit already installed."
else
    echo "Please install pre-commit in a virtual environment:"
    echo "python3 -m venv .venv"
    echo ".venv/bin/pip install pre-commit"
fi

if [[ -f .pre-commit-config.yaml ]] && command -v pre-commit &> /dev/null; then
    pre-commit install
fi

# Environment configuration
echo
echo ">>> Configuring environment..."

if [[ -f deploy/.env.example ]]; then
    if [[ ! -f deploy/.env ]]; then
        cp deploy/.env.example deploy/.env
        echo "Created deploy/.env from template."
        echo "IMPORTANT: Set your INFLUX_PASSWORD and INFLUX_TOKEN."
    else
        echo "deploy/.env already exists. Keeping existing configuration."
    fi
else
    echo "Warning: deploy/.env.example not found."
fi

# Build
echo
echo ">>> Configuring CMake..."

cmake -B build

echo
echo "=== Setup completed ==="
echo
echo "Next steps:"
echo "1. Configure credentials in deploy/.env"
echo "2. Log out and back in if Docker group membership changed"
echo "3. Build: cmake --build build"
echo "4. Test:  ctest --test-dir build --output-on-failure"
echo "5. Start services: docker compose -f deploy/docker-compose.yml up -d"
