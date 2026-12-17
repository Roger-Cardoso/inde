"""Send WM_DELETE_WINDOW to an observed test window, without global shortcuts."""
import ctypes

def close_window(display, window):
    x = ctypes.CDLL('libX11.so.6')
    x.XOpenDisplay.argtypes = [ctypes.c_char_p]
    x.XOpenDisplay.restype = ctypes.c_void_p
    x.XInternAtom.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
    x.XInternAtom.restype = ctypes.c_ulong
    class Data(ctypes.Union):
        _fields_ = [('l', ctypes.c_long * 5), ('b', ctypes.c_char * 20)]
    class Client(ctypes.Structure):
        _fields_ = [('type', ctypes.c_int), ('serial', ctypes.c_ulong),
                    ('send_event', ctypes.c_int), ('display', ctypes.c_void_p),
                    ('window', ctypes.c_ulong), ('message_type', ctypes.c_ulong),
                    ('format', ctypes.c_int), ('data', Data)]
    class Event(ctypes.Union):
        _fields_ = [('client', Client), ('pad', ctypes.c_long * 24)]
    x.XSendEvent.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int,
                            ctypes.c_long, ctypes.POINTER(Event)]
    x.XCloseDisplay.argtypes = [ctypes.c_void_p]
    x.XFlush.argtypes = [ctypes.c_void_p]
    connection = x.XOpenDisplay(display.encode())
    if not connection:
        raise RuntimeError('Display de teste indisponível')
    try:
        event = Event()
        event.client.type = 33
        event.client.display = connection
        event.client.window = window
        event.client.message_type = x.XInternAtom(connection, b'WM_PROTOCOLS', 0)
        event.client.format = 32
        event.client.data.l[0] = x.XInternAtom(connection, b'WM_DELETE_WINDOW', 0)
        if not x.XSendEvent(connection, window, 0, 0, ctypes.byref(event)):
            raise RuntimeError('Janela de teste não confirmou o pedido de fechamento')
        x.XFlush(connection)
    finally:
        x.XCloseDisplay(connection)
