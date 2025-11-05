#!/bin/bash

echo "Installing dependencies for Currency Arbitrage Bot..."

# Check if Homebrew is installed
if ! command -v brew &> /dev/null; then
    echo "Homebrew not found. Installing Homebrew..."
    /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
fi

# Install libwebsockets
echo "Installing libwebsockets..."
brew install libwebsockets

# Install pkg-config if not already installed
if ! command -v pkg-config &> /dev/null; then
    echo "Installing pkg-config..."
    brew install pkg-config
fi

# Install nlohmann/json (via Homebrew or vcpkg)
echo "Checking for nlohmann/json..."
if ! pkg-config --exists nlohmann_json 2>/dev/null; then
    echo "nlohmann/json not found. It may need to be installed via vcpkg or included as header-only."
    echo "If build fails, you may need to install nlohmann/json manually."
fi

# Install curl if not already installed
if ! command -v curl &> /dev/null; then
    echo "Installing curl..."
    brew install curl
fi

echo "Dependencies installed successfully!"
echo "You can now build the project with:"
echo "mkdir build && cd build && cmake .. && make"
echo "To run the bot, use: ./currency_arbitrage_bot"