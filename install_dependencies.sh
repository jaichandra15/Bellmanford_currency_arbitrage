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
echo "Installing pkg-config..."
brew install pkg-config

echo "Dependencies installed successfully!"
echo "You can now build the project with:"
echo "mkdir build && cd build && cmake .. && make"
echo "To run the bot, use: ./currency_arbitrage_bot"