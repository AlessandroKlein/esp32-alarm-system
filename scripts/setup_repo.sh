#!/bin/bash
# ESP32 Alarm System - GitHub Repository Setup Script
# Run this script after creating the GitHub repository

set -e

REPO_URL="https://github.com/yourusername/esp32-alarm-system.git"
REPO_NAME="esp32-alarm-system"

echo "=== ESP32 Alarm System Repository Setup ==="
echo ""

# Check if we're in the right directory
if [ ! -f "platformio.ini" ] && [ ! -f "CMakeLists.txt" ]; then
    echo "Error: Run this script from the esp32-alarm-system directory"
    exit 1
fi

# Initialize git if not already
if [ ! -d ".git" ]; then
    echo "Initializing git repository..."
    git init
    git branch -M main
else
    echo "Git repository already initialized"
fi

# Add remote if not exists
if ! git remote get-url origin >/dev/null 2>&1; then
    echo "Adding GitHub remote..."
    git remote add origin "$REPO_URL"
else
    echo "Remote 'origin' already exists"
    git remote set-url origin "$REPO_URL"
fi

# Create .github directory if not exists
mkdir -p .github/workflows

# Add all files
echo "Adding files to git..."
git add .

# Check status
echo ""
echo "Git status:"
git status --short

# Commit
echo ""
read -p "Enter commit message (or press Enter for default): " COMMIT_MSG
if [ -z "$COMMIT_MSG" ]; then
    COMMIT_MSG="Initial commit: ESP32 Alarm System with multi-target support"
fi

git commit -m "$COMMIT_MSG"

# Push to GitHub
echo ""
read -p "Push to GitHub now? (y/N): " PUSH_NOW
if [[ "$PUSH_NOW" =~ ^[Yy]$ ]]; then
    echo "Pushing to GitHub..."
    git push -u origin main
    
    echo ""
    echo "=== Repository Setup Complete ==="
    echo ""
    echo "Next steps:"
    echo "1. Go to https://github.com/yourusername/esp32-alarm-system/settings/pages"
    echo "2. Enable GitHub Pages from 'main' branch /docs folder (or use GitHub Actions)"
    echo "3. Go to Settings > Secrets and add:"
    echo "   - Any secret tokens needed for CI/CD"
    echo "4. Create a release on GitHub to trigger the release workflow"
    echo ""
    echo "To build locally:"
    echo "  ESP-IDF: idf.py -DIDF_TARGET=esp32s3 build flash monitor"
    echo "  PlatformIO: pio run -e esp32s3 -t upload"
else
    echo ""
    echo "Repository initialized locally. Push when ready with:"
    echo "  git push -u origin main"
fi