@echo off
rem Stand-in for two players on this computer: a server and two clients, each with a child.
start /b node scripts\beat.mjs server
start /b node scripts\beat.mjs client1
start /b node scripts\beat.mjs client2
echo play: server and two clients started
node scripts\beat.mjs main
