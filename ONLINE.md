# Playing online

Dead Man's Ante and Last Stock share one little server and one settings file. The server only passes packets on between the players of a room.

## 1. Start the server
On any computer with Python 3:

    python3 server/relay.py          # UDP port 7777

- **Same house:** use the computer's local address, for example `192.168.1.20` (`ip addr` shows it).
- **Different houses:** the server must be reachable from outside. Either forward UDP port 7777 in the router to that computer
  and give the others your public address, or run it on a small rented server, or use a tunnel that supports UDP.
  Whoever has the address can use the server; close it when you are done.

## 2. Get the DS on a wifi network
A DS or DS Lite can only join 2.4 GHz networks that are **open or WEP**. A normal WPA home network does not work. This is a limit of the console.
The easy way is a phone hotspot **without a password on 2.4 GHz**, switched on only while you play. For a server at home, the
DS on a hotspot counts as "a different house".
In melonDS choose the network "melonAP" (Config, Wifi settings, indirect mode); no other setup is needed.

## 3. In the game
Online: choose the network, type the server address (`192.168.1.20`, a name, or with a port `example.org:9000`), then one player opens a room and
tells the others the 4 letters. "Anyone who is waiting" finds others who pressed the same button.
The settings are kept in `/ds-online.cfg` on the card, for both games: line 1 the server, line 2 the network, line 3 its WEP key. You can also write it on a computer.

If somebody's connection drops for a moment, the game waits for them.
