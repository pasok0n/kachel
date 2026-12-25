# Build with Distrobox

The compiler and development packages stay in a container. The finished app is
installed to `~/.local` and runs on your system without the container.

You need [Distrobox](https://distrobox.it) and Podman, and the project has to be
somewhere in your home folder. Run the commands from the project folder.

## Install

```bash
packaging/distrobox.sh install
```

This picks the container that matches your distro and version, builds Kachel in
it and installs the result. At the end it shows the command for the few packages
Kachel needs to run. Plasma already brings most of them.

After a big system upgrade, run `clean` and then `install` again.

## Test on other distros

```bash
packaging/distrobox.sh test
```

Builds Kachel on Fedora, Arch, Debian and Ubuntu, runs the tests and checks that
it starts. To test only one and then open that version:

```bash
packaging/distrobox.sh test arch
packaging/distrobox.sh run arch ~/Pictures
```

## Clean up

```bash
packaging/distrobox.sh clean
```

Deletes the containers and their builds. The installed app stays.
