#!/bin/bash

# Specify the virtual environment directory
VENV_DIR="venv"

# Specify the requirements file
REQUIREMENTS_FILE="requirements.txt"

# Check if the virtual environment exists
if [ ! -d "$VENV_DIR" ]; then
    echo "Virtual environment not found. Creating one..."
    python3 -m venv "$VENV_DIR"
    echo "Virtual environment created in '$VENV_DIR'."

    # Activate the virtual environment
    source "$VENV_DIR/bin/activate"

    # Upgrade pip and install dependencies if requirements file exists
    pip install --upgrade pip setuptools
    if [ -f "$REQUIREMENTS_FILE" ]; then
        echo "Installing dependencies from '$REQUIREMENTS_FILE'..."
        pip install -r "$REQUIREMENTS_FILE"
    else
        echo "No requirements file found. Virtual environment is ready."
    fi
else
    echo "Virtual environment already exists. Activating..."
    echo "Please note that this script needs to used with 'source setup_venv.sh' instead of running it directly"
    # Activate the virtual environment
    source "$VENV_DIR/bin/activate"
fi

# Confirm activation
echo "Virtual environment is now active. Use 'deactivate' to exit."
