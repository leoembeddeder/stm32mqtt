\# Smart Ambulance IoT System



An IoT-based smart ambulance system that monitors patient 

vitals in real time and routes ambulances to the nearest 

hospital branch.



\## Tech Stack

| Layer | Technology |

|-------|-----------|

| Embedded | STM32F407G-DISC1 + MAX30102 + ESP8266 |

| Protocol | MQTT (HiveMQ Cloud) |

| Backend | Flask (Python) + SQLAlchemy |

| Database | Google Cloud SQL (MySQL) |

| Frontend | React + Vite + Recharts |



\## Project Structure

smart-ambulance-iot/

├── firmware/     # STM32 C firmware

├── backend/      # Flask Python server  

└── frontend/     # React dashboard



\## Features

\- Real time heart rate and SpO2 monitoring

\- Automatic urgency score calculation

\- Nearest hospital branch routing

\- Live dashboard for hospital staff

\- Electronic Patient Care Report (ePCR)

