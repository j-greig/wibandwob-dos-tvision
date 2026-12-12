# How the desk pictures are made

Every desk picture on this page is a screenshot of the real WibWob-DOS desk in a browser, not a drawing.
`tools/explainer/shoot.js` opens the one-file browser build of the desk, types each request from the
page's `shots.json`, waits for the desk to finish, and saves the desk alone as a PNG. The desk is reloaded
before every picture, so each one starts from the same opening desk. Run it again and the pictures and the
programs under them are made fresh.
