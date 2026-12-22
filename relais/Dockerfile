FROM python:3.13-alpine
COPY relais.py /relais.py
USER nobody
EXPOSE 33330/udp 33330/tcp
CMD ["python3", "-u", "/relais.py"]
