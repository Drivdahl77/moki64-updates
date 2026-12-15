// MOKI 64 test script: loaded by the page about:jstest2
document.getElementById('h').textContent = 'The script file loaded';
document.getElementById('p').textContent = 'This text was written by a script that came from a separate file on the Internet (' + [1, 2, 3].map(n => n * 10).join(', ') + ').';
