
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
    mosquitto-clients \
    clang-format-18 \
    clang-tidy-18 \
    nlohmann-json3-dev \
    libpaho-mqttpp-dev \
    libpaho-mqtt-dev \
    python3-pip \
    python3-venv

# Docker
echo
echo ">>> Checking Docker..."

if ! command -v docker &> /dev/null; then
    echo "Docker not found. Installing Docker..."
    sudo apt install -y docker.io
else
    echo "Docker already installed."
fi

# Docker Compose
if ! docker compose version &> /dev/null; then
    echo "Docker Compose not found. Installing Docker Compose..."

    if dpkg -s moby-compose &> /dev/null; then
        echo "Moby Compose is installed but not working."
        echo "Please check your Docker installation."
        exit 1
    fi

    sudo apt install -y docker-compose-v2
else
    echo "Docker Compose already available."
fi

# Docker group (only if using local Docker daemon)
if getent group docker > /dev/null; then
    if ! id -nG "$USER" | grep -qw docker; then
        sudo usermod -aG docker "$USER"
        echo "Added $USER to docker group."
        echo "Please log out and back in for this to take effect."
    fi
fi

# Pre-commit
echo
echo ">>> Setting up pre-commit..."

if ! command -v pre-commit &> /dev/null; then
    echo "pre-commit not found."
    echo "Install using:"
    echo "python3 -m venv .venv"
    echo ".venv/bin/pip install pre-commit"
else
    echo "pre-commit already installed."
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
        echo "IMPORTANT: Configure your credentials."
    else
        echo "deploy/.env already exists. Keeping existing configuration."
    fi
fi

# CMake configuration
echo
echo ">>> Configuring CMake..."

cmake -B build

echo
echo "=== Setup completed ==="
echo
echo "Next steps:"
echo "1. Configure credentials in deploy/.env"
echo "2. Build: cmake --build build"
echo "3. Test:  ctest --test-dir build --output-on-failure"
echo "4. Start services: docker compose -f deploy/docker-compose.yml up -d"
