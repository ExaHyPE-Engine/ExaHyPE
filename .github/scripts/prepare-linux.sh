#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Frees disk space and adds swap space on a Linux runner, so the images and the builds fit on it.
# Usage: bash .github/scripts/prepare-linux.sh

set -euo pipefail

sudo rm -rf /usr/local/lib/android /usr/share/dotnet /opt/ghc /opt/hostedtoolcache /usr/local/.ghcup \
  /usr/share/swift /usr/lib/jvm /usr/local/share/boost /opt/microsoft /opt/google /usr/local/share/chromium
sudo docker image prune --all --force >/dev/null

RootFree=$(df --output=avail -B1 / | tail -1)
MntFree=$(df --output=avail -B1 /mnt | tail -1)
if [ "${MntFree}" -gt "${RootFree}" ]; then
  Configuration=/etc/docker/daemon.json
  if [ -s "${Configuration}" ]; then
    jq '. + {"data-root": "/mnt/docker"}' "${Configuration}" >/tmp/daemon.json
  else
    echo '{"data-root": "/mnt/docker"}' >/tmp/daemon.json
  fi
  sudo systemctl stop docker.socket docker
  sudo install -m 644 /tmp/daemon.json "${Configuration}"
  sudo systemctl start docker
fi

if mountpoint -q /mnt; then
  sudo swapoff -a
  sudo rm -f /mnt/swapfile
  sudo fallocate -l 16G /mnt/swapfile
  sudo chmod 600 /mnt/swapfile
  sudo mkswap /mnt/swapfile >/dev/null
  sudo swapon /mnt/swapfile
fi

df -h / /mnt
free -h
docker info --format 'Docker storage: {{.DockerRootDir}}'
