def fib(n) if n<2 then n else fib(n-1)+fib(n-2)
def poly(x) (((((((((x+1)*x+1)*x+1)*x+1)*x+1)*x+1)*x+1)*x+1)*x+1)*x+1
def derivative(x) grad poly(x)
def fd(x) (poly(x+0.00001)-poly(x-0.00001))/0.00002
