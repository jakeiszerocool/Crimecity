#!/bin/bash
# Takes the pictures of -TownShots on a machine without a graphics card. Run by the Unreal check after the city is imported.
# Unreal draws with Mesa's software Vulkan driver, which has to be newer than the one Epic's image can install, so the
# game runs in a second container that borrows Unreal from the first ("ue").
UE=/home/ue4/UnrealEngine/Engine
# Everything heavy is off, so the light is flatter than in the real game. The sky lights the town all at once instead of over many
# frames, because this machine draws about one a second.
LIGHT="r.DynamicGlobalIlluminationMethod=0,r.ReflectionMethod=0,r.Shadow.Virtual.Enable=0,r.Nanite=0,r.AntiAliasingMethod=1,r.VolumetricFog=0,r.PSOPrecaching=0,r.SkyLight.RealTimeReflectionCapture.TimeSlice=0"
mkdir -p logs

# Where the first container's files are on this machine depends on how Docker stores them. Only root can look.
root=""
for try in "$(docker inspect -f '{{.GraphDriver.Data.MergedDir}}' ue 2> /dev/null)" $(sudo findmnt -rn -t overlay -o TARGET); do
  if sudo test -d "$try$UE/Binaries/Linux"; then root=$try; break; fi
done
if [ -z "$root" ]; then echo "Can't find Unreal's files. Docker uses $(docker info -f '{{.Driver}}')"; sudo findmnt -rn -o TARGET,FSTYPE | tail -n 20; exit 1; fi
docker run -d --name camera -v "$root/home/ue4:/home/ue4" -v "$PWD:/project" -w /project ubuntu:26.04 sleep infinity > /dev/null
docker exec camera bash -c 'apt-get update -q && apt-get install -yq mesa-vulkan-drivers vulkan-tools fontconfig libnss3 libgbm1 libxkbcommon0 libdrm2 libx11-xcb1 libxcomposite1 libxdamage1 libxfixes3 libxrandr2 libpango-1.0-0 libcairo2 "libasound2*" "libatk1.0-0*" "libatk-bridge2.0-0*" "libcups2*"' > logs/camera.log 2>&1 || tail -n 5 logs/camera.log
docker exec camera bash -c 'vulkaninfo --summary 2>&1 | grep -E "deviceName|driverInfo|apiVersion"'
docker exec ue rm -rf /project/Saved/Town /project/Saved/TownShots # start fresh

docker exec --user 1000:1000 -e HOME=/home/ue4 camera timeout 6000 "$UE/Binaries/Linux/UnrealEditor-Cmd" /project/CrimeTown.uproject -game -TownShots -ExecCmds="DisableAllScreenMessages" \
  -RenderOffscreen -vulkan -AllowCPUDevices -dpcvars="$LIGHT" -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nosound -stdout -FullStdOutLogOutput > logs/photos.log 2>&1
echo "Unreal stopped with $?"
grep -E "Town shots" logs/photos.log | tail -n 2
if ! compgen -G "Saved/TownShots/*.png" > /dev/null; then
  grep -n -E -m 1 "Critical error|Fatal error|Assertion failed|Caught signal|error while loading" logs/photos.log | cut -d: -f1 | while read -r at; do sed -n "$((at > 25 ? at - 25 : 1)),$((at + 45))p" logs/photos.log | cut -c1-260; done
  tail -n 5 logs/photos.log | cut -c1-260
  # The names of the settings that could help
  docker exec ue bash -c "strings -el $UE/Binaries/Linux/libUnrealEditor-VulkanRHI.so 2> /dev/null | grep -iE '^r\.Vulkan\.[A-Za-z.]+$|descriptorbuffer' | sort -u | paste -sd' '"
  exit 1
fi

# Copies go in the log too, big enough to read the words on a screen, for anyone who can read the log but not download files.
command -v convert > /dev/null || sudo apt-get install -yq imagemagick > /dev/null
for f in Saved/TownShots/*.png; do
  convert "$f" -quality 74 small.jpg && base64 -w 6000 small.jpg | sed "s/^/PHOTO $(basename "$f" .png) /"
done
