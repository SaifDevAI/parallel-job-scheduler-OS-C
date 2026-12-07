FROM node:20-bookworm
WORKDIR /app
COPY package*.json ./
RUN npm install
COPY . .
RUN npm run test:c && npm run build && npm test
ENV HOST=0.0.0.0
EXPOSE 3000
CMD ["npm", "start"]
