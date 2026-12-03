# Lista teclas e eixos que um /dev/input/eventN declara (EVIOCGBIT/EVIOCGABS), sem ler eventos.
import fcntl, struct, sys, array
def IOC(d,t,n,s): return (d<<30)|(s<<16)|(ord(t)<<8)|n
fd=open(sys.argv[1],'rb')
def bits(ev,size):
    buf=array.array('B',[0]*size); fcntl.ioctl(fd, IOC(2,'E',0x20+ev,size), buf, True)
    return [i for i in range(size*8) if buf[i//8]>>(i%8)&1]
name=array.array('B',[0]*256); fcntl.ioctl(fd, IOC(2,'E',0x06,256), name, True)
print('nome:', bytes(name).split(b'\0')[0].decode())
print('teclas:', bits(1,96))
for a in bits(3,8):
    b=array.array('i',[0]*6); fcntl.ioctl(fd, IOC(2,'E',0x40+a,24), b, True)
    print(f'eixo {a}: valor {b[0]} min {b[1]} max {b[2]} fuzz {b[3]} flat {b[4]}')
