from i3ipc import Connection, Event
from datetime import datetime
import sys, threading, time

sway = Connection()
tree = sway.get_tree()
global bar1, bar2
bar1 = "{S+}"
bar2 = "{S-}"
clock = "{r}"
focused = "{B#383838}"

def get_workspaces(min, max, bar):
    workspaces = sway.get_workspaces()
    for x in workspaces:
        num = x.__getattribute__("num")
        primary = x.__getattribute__("focused")
        name = str(num)
        if num < max and num > min:
            if primary == True:
                bar += focused + "{O6}" + name + "{O6}" + "{B-}"
            else:
                bar += "{O6}" + name + "{O6}"
    return bar

def get_clock():
    global clock
    while True:
        clock = "{r}"
        now = datetime.now()
        local_time = now.strftime("%H:%M")
        clock += focused + "{O6}" + local_time + "{O6}" + "{B-}"
        time.sleep(0.1)

def refresh_bar():
    print(bar1, end='')
    print(clock, end='')
    print(bar2, end='')
    print(clock)
    sys.stdout.flush()


def workspace_event(self, e):
    global bar1, bar2
    bar1 = "{S+}"
    bar2 = "{S-}"
    bar1 = get_workspaces(0, 11, bar1)
    bar2 = get_workspaces(10, 21, bar2)
    refresh_bar()

def start_bar():
    while True:
        refresh_bar()
        time.sleep(1)

time.sleep(0.7)
bar1 = get_workspaces(0, 11, bar1)
bar2 = get_workspaces(10, 21, bar2)
t1 = threading.Thread(target=get_clock, args=[])
t1.start()
t2 = threading.Thread(target=start_bar, args=[])
t2.start()
sway.on(Event.WORKSPACE_FOCUS, workspace_event)
sway.on(Event.WINDOW_MOVE, workspace_event)
sway.main()
t1.join()
t2.join()
