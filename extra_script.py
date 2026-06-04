import socket
Import("env")

def resolve_mqtt_broker(source, target, env):
    try:
        ip = socket.gethostbyname("broker.hivemq.com")
        print(f"[DNS Resolver] broker.hivemq.com → {ip}")
        env.Append(CPPDEFINES=[("MQTT_BROKER_IP", f'\\"{ip}\\"')])
    except Exception as e:
        fallback = "35.156.238.77"
        print(f"[DNS Resolver] Échec DNS, utilisation du fallback : {fallback}")
        env.Append(CPPDEFINES=[("MQTT_BROKER_IP", f'\\"{fallback}\\"')])

env.AddPreAction("buildprog", resolve_mqtt_broker)