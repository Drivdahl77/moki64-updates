# 0.33.0: PRINTER command
In MOKI 64 type:  PRINTER 192.168.1.114
It asks the printer (IPP on port 631) its make/model, state, whether it accepts jobs, and the document formats it accepts (application/pdf? image/urf? image/jpeg?). Writes nothing; prints nothing.
Next step (not in this version): print straight to the printer once we know which format it takes.
Compiles; not yet run against a real printer.
