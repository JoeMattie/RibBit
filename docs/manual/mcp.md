---
type: how-to
title: Connect a local MCP client
tags: [desktop, settings, MCP]
---

# Connect a local MCP client

Use the desktop app to let an agent on your computer inspect and edit the open song. The Model Context Protocol (MCP) server is off by default. Neither browser version runs it.

Connect only a client you trust. Its tools can change notes, start playback, save songs, and export audio.

1. Open **Options** > **Settings** > **MCP**.
2. Turn on **Enable local MCP server**. Check that the status reads **Running on** followed by a local address.
3. Click **Copy config**. Add the RibBit entry to your client's MCP configuration. If the client asks for a Streamable HTTP address, use **Copy URL** instead.
4. Keep RibBit open. Ask the agent to list the tracks in the current song.

![The desktop MCP tab with the server stopped, the port field, Copy config, and Copy URL.](../images/settings-mcp.png)

If the port is busy, enter another available port and click **Apply**. Turn the server on if necessary. Copy the updated configuration to your client.

To stop access, clear **Enable local MCP server**. Closing **Settings** leaves the server running.

See [the 93 tools by task](version-notes.md#desktop-mcp-tools) or [return to the manual](../manual.md).
